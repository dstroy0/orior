// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// fits.c: the units of a FITS file walked header by header, and the lattice of one read as little-endian elements.
// The lattice is an image, a row per group of random groups, or a table's rows of bytes. A unit with no data gives
// its header
#include "cellularum_laboro/cellularum_laboro.h"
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cards, .bytes = EMBED_SIZEOF(*cards), .val = 0);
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
static unsigned int fits_string_text(const unsigned char *card, char *text, unsigned int capacity, unsigned int *length)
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
    if (!fits_string_text(card, text, EMBED_SIZEOF(text), &length))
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
    if ((index < 1LL) || !fits_string_text(card, text, EMBED_SIZEOF(text), &length))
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
                   : fits_string_is(card, "GZIP_1", 1u)                                         ? FITS_CODEC_GZIP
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
        ((unsigned long long)(embed_word)bytes != bytes))
    {
        return 0u;
    }
    if (bytes == 0ULL)
    {
        return 1u;
    }
    if (source->memory != EMBED_NULL)
    {
        // a read outside the window fails as a read past the file's end does
        const unsigned long long at = offset - source->base;
        if ((offset < source->base) || (at > source->memory_bytes) || (bytes > (source->memory_bytes - at)))
        {
            return 0u;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = source->memory + at, .bytes = (embed_word)bytes);
        return 1u;
    }
    const EngineFileRange range = {source->path, offset, bytes, out};
    const long long got = source->tools->read(&range); // NOSONAR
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
    const long long half = (bits == 8u) ? -128LL : (bits == 16u) ? 32768LL : (bits == 32u) ? 2147483648LL : 0LL;
    const unsigned int moved =
        ((real == 0u) && (cards->scaled == 0u) && (cards->scale == 1LL) && (half != 0LL) && (cards->zero == half)) ? 1u
                                                                                                                   : 0u;
    extent->element_bytes = bits / 8u;
    extent->element_type = (real != 0u)                      ? ENGINE_ELEMENT_FLOAT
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lattice, .bytes = EMBED_SIZEOF(*lattice), .val = 0);
    lattice->at = unit->data_at;
    lattice->bytes = unit->data_bytes;
    const unsigned long long element_bytes =
        (unsigned long long)((cards->bitpix < 0LL) ? -cards->bitpix : cards->bitpix) / 8ULL;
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
        if ((cards->naxis > (long long)ENGINE_ARRAY_RANK) ||
            !fits_element(cards, cards->bitpix, extent, &lattice->flip))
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
    if (!fits_multiply(cards->first_size, element_bytes, &row_bytes) ||
        !fits_multiply(row_bytes, cards->rest, &main_bytes) || (main_bytes > unit->data_bytes))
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
    return ((form == FITS_FORM_IMAGE) || (form == FITS_FORM_TILED))    ? 0u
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
    if (!FITS_CHECK((member == EMBED_NULL) || fits_member_place(member, &wanted), member, error, ENGINE_ERROR_REQUEST))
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
        if ((member != EMBED_NULL) && (place == wanted))
        {
            *unit = found;
            *lattice = candidate;
            return FITS_CHECK(readable != 0u, &found, error, ENGINE_ERROR_REQUEST) ? 1u : 0u;
        }
        if ((member == EMBED_NULL) && (readable != 0u) && (fits_form_rank(candidate.form) < best))
        {
            best = fits_form_rank(candidate.form);
            *unit = found;
            *lattice = candidate;
        }
        at = found.next_at;
    }
    if ((member == EMBED_NULL) && (best < 3u))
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
    if (!FITS_CHECK((path != EMBED_NULL) && (tools != EMBED_NULL) && (tools->read != EMBED_NULL) &&
                        (tools->size != EMBED_NULL),
                    tools, error, ENGINE_ERROR_REQUEST))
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
    source->memory = EMBED_NULL;
    source->length = (unsigned long long)size;
    source->base = 0ULL;
    source->memory_bytes = 0ULL;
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = EMBED_SIZEOF(*side), .val = 0);
}

unsigned int fits_side_taken(const FitsSource *source, unsigned long long bytes, unsigned long long leaves,
                             EngineSideBytes *side, EngineError *error)
{
    // the name begins past the last separator of either kind
    const char *const slash = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = source->path,
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '/');
    const char *const back = EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = source->path,
                                        .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\\');
    const char *const last = ((back != EMBED_NULL) && ((slash == EMBED_NULL) || (back > slash))) ? back : slash;
    const char *const name = (last != EMBED_NULL) ? (last + 1) : source->path;
    const unsigned long long name_length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = EMBED_SIZEOF(*side), .val = 0);
    const embed_word words = (embed_word)leaves + 1u;
    // The side is a local of the ingest, which gives it back before its call returns. It outlasts this call, and so it
    // is on the persistent tier
    side->pixel_at = (unsigned long long *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    side->pixel_stored = (unsigned long long *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    side->byte_start = (unsigned long long *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    side->bytes = (unsigned char *)(((unsigned long long)(embed_word)bytes == bytes)
                                        ? platform_cell_taken((embed_word)bytes + 1u, platform_place_g_program_owner,
                                                              PLATFORM_TIER_PERSISTENT)
                                        : EMBED_NULL);
    side->name_start = (unsigned long long *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    side->names = (char *)platform_cell_taken((embed_word)name_length + 1u, platform_place_g_program_owner,
                                              PLATFORM_TIER_PERSISTENT);
    side->member_crc = (unsigned long long *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    side->member_bytes = (unsigned long long *)platform_cell_cleared(
        words, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (!FITS_CHECK((leaves != 0ULL) && (side->pixel_at != EMBED_NULL) && (side->pixel_stored != EMBED_NULL) &&
                        (side->byte_start != EMBED_NULL) && (side->bytes != EMBED_NULL) &&
                        (side->name_start != EMBED_NULL) && (side->names != EMBED_NULL) &&
                        (side->member_crc != EMBED_NULL) && (side->member_bytes != EMBED_NULL),
                    side, error, ENGINE_ERROR_RESOURCE))
    {
        fits_side_release(side);
        return 0u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->names, .src = name, .bytes = (embed_word)name_length);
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

// One unit of the file that the construction set rebuilds from a lattice, and its leaf. A tile-compressed unit keeps a
// byte per tile, `rows` of them, and its holes are the tiles its coder writes again. Any other unit's hole is the run
// of its lattice. `kinds_at` and `holes_at` place the leaf's record and holes in the caller's cells. A grid leaf's
// image goes into square tiles of side `grid`, and its record is `grid_bytes` long
typedef struct
{
    FitsUnit unit;
    FitsLattice lattice;
    unsigned long long rows;
    unsigned long long kinds_at;
    unsigned long long holes_at;
    unsigned long long holes;
    unsigned long long grid;
    unsigned long long grid_bytes;
} FitsLeaf;

// The grid of tiles of side `side` over the image of `lattice`, where the image has a y and an x. The record's
// pointers stay EMBED_NULL. 1, or 0 where the lattice is no plain image of two axes or more
static unsigned int fits_grid_shape(const FitsLattice *lattice, unsigned long long side, FitsGrid *grid)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = grid, .bytes = EMBED_SIZEOF(*grid), .val = 0);
    const EngineArrayExtent *const extent = &lattice->extent;
    const unsigned int rank = extent->rank;
    // A side from a damaged record may be any word. A side over the sum of the two axes is no grid of the image. The
    // bound keeps the tile counts from a wrap
    if ((lattice->form != FITS_FORM_IMAGE) || (rank < 2u) || (side == 0ULL) ||
        (side > (extent->sizes[rank - 2u] + extent->sizes[rank - 1u])))
    {
        return 0u;
    }
    unsigned long long outer = 1ULL;
    unsigned int sized = 1u;
    for (unsigned int axis = 0u; axis < (rank - 2u); axis += 1u)
    {
        sized &= fits_multiply(outer, extent->sizes[axis], &outer);
    }
    grid->side = side;
    grid->outer = outer;
    grid->rows = extent->sizes[rank - 2u];
    grid->columns = extent->sizes[rank - 1u];
    grid->tiles_y = (grid->rows + side - 1ULL) / side;
    grid->tiles_x = (grid->columns + side - 1ULL) / side;
    grid->data_at = lattice->at;
    grid->data_bytes = lattice->bytes;
    grid->flip = lattice->flip;
    grid->extent = *extent;
    unsigned long long bytes = 0ULL;
    // the image's elements are the run of its data, with no fill between its rows
    return sized && (grid->rows != 0ULL) && (grid->columns != 0ULL) && fits_multiply(outer, grid->rows, &bytes) &&
           fits_multiply(bytes, grid->columns, &bytes) && fits_multiply(bytes, extent->element_bytes, &bytes) &&
           (bytes == lattice->bytes);
}

// the bytes of a grid's record: its head, then a kind and an element for each tile
static unsigned long long fits_grid_record_bytes(const FitsGrid *grid)
{
    return FITS_GRID_HEAD + ((grid->tiles_y * grid->tiles_x) * (1ULL + grid->extent.element_bytes));
}

// the bytes of the record that open a leaf's side bytes, from its word in pixel_stored
static unsigned long long fits_stored_records(unsigned long long stored)
{
    return ((stored & FITS_STORED_GRID) != 0ULL) ? (stored & ~FITS_STORED_GRID)
                                                 : ((stored != 0ULL) ? (stored - 1ULL) : 0ULL);
}

// The record of a grid leaf, where the side holds `leaf` as one: its bytes and its count of tiles. EMBED_NULL for any
// other
static const unsigned char *fits_grid_record(const EngineSideBytes *side, unsigned long long leaf,
                                             unsigned long long *tiles)
{
    *tiles = 0ULL;
    if ((side == EMBED_NULL) || (leaf >= side->leaves) || ((side->pixel_stored[leaf] & FITS_STORED_GRID) == 0ULL))
    {
        return EMBED_NULL;
    }
    const unsigned long long bytes = fits_stored_records(side->pixel_stored[leaf]);
    const unsigned char *const record = side->bytes + side->byte_start[leaf];
    if ((bytes < FITS_GRID_HEAD) || (bytes > (side->byte_start[leaf + 1ULL] - side->byte_start[leaf])))
    {
        return EMBED_NULL;
    }
    // a tile takes its kind and at least one byte of element
    const unsigned long long count =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 16u, .width = MMGR_ENDIAN_64);
    *tiles = ((count != 0ULL) && (count <= ((bytes - FITS_GRID_HEAD) / 2ULL))) ? count : 0ULL;
    return (*tiles != 0ULL) ? record : EMBED_NULL;
}

unsigned long long fits_leaf_grid(const EngineSideBytes *side, unsigned long long leaf)
{
    unsigned long long tiles = 0ULL;
    const unsigned char *const record = fits_grid_record(side, leaf, &tiles);
    return (record != EMBED_NULL) ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record, .width = MMGR_ENDIAN_64)
                                  : 0ULL;
}

unsigned long long fits_leaf_crystals(const EngineSideBytes *side, unsigned long long leaf)
{
    unsigned long long tiles = 0ULL;
    const unsigned char *const record = fits_grid_record(side, leaf, &tiles);
    if (record == EMBED_NULL)
    {
        return 1ULL;
    }
    unsigned long long crystals = 0ULL;
    for (unsigned long long tile = 0ULL; tile < tiles; tile += 1ULL)
    {
        crystals += (record[FITS_GRID_HEAD + tile] == FITS_GRID_CRYSTAL) ? 1ULL : 0ULL;
    }
    return crystals;
}

// a tile not yet met in the scan, which only the scan's own record holds
#define FITS_GRID_UNSEEN 2u

// 1 where the `bytes` bytes at `one` and at `other` are the same
static unsigned int fits_same_element(const unsigned char *one, const unsigned char *other, unsigned int bytes)
{
    unsigned int same = 1u;
    for (unsigned int at = 0u; at < bytes; at += 1u)
    {
        same &= (one[at] == other[at]) ? 1u : 0u;
    }
    return same;
}

// the bytes of the file the CRC-32 reads at once over a hole, which the side bytes do not hold. A grid's reads take
// whole rows in bands of up to this many bytes. Each read of the file costs a call to the system and a wait on the
// disk. One row may be only a few kilobytes
#define FITS_CRC_BLOCK (1ULL << 20u)

// The share of a tile's bytes that a band of its rows may take. A tile's read holds its band beside the tile's
// elements and lanes. An eighth keeps the band to a quarter byte a lane, well under the coder's room
#define FITS_GRID_BAND_SHARE 8ULL

// The whole rows of the grid's image that one read takes: the rows that fit FITS_CRC_BLOCK and `most` bytes, and 0
// where one row is over them. The memory budget that set the tile's side bounds `most`
static unsigned long long fits_grid_band_rows(const FitsGrid *grid, unsigned long long most)
{
    const unsigned long long room = (most < FITS_CRC_BLOCK) ? most : FITS_CRC_BLOCK;
    return room / (grid->columns * grid->extent.element_bytes);
}

// The grid's image read once, a band of rows at a time, for its record and the file's CRC-32. The record takes the
// head, a kind for each tile and each tile's first element. A tile stays constant while each element it meets is its
// first. The read holds a band of the image's rows, or one row where a row is over the band's bytes
static unsigned int fits_grid_scanned(const FitsSource *source, const FitsGrid *grid, unsigned char *record,
                                      unsigned long long *crc, EngineError *error)
{
    const unsigned int element_bytes = grid->extent.element_bytes;
    const unsigned long long tiles = grid->tiles_y * grid->tiles_x;
    const unsigned long long row_bytes = grid->columns * element_bytes;
    unsigned char *const kinds = record + FITS_GRID_HEAD;
    unsigned char *const values = kinds + tiles;
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record, .val = grid->side, .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record + 8u, .val = grid->data_bytes,
                     .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = record + 16u, .val = tiles, .width = MMGR_ENDIAN_64);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = kinds, .bytes = (embed_word)tiles, .val = FITS_GRID_UNSEEN);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = values, .bytes = (embed_word)(tiles * element_bytes), .val = 0);
    // the scan holds no tile, and so its band may take a whole tile's bytes
    const unsigned long long tile_bytes = grid->outer * grid->side * grid->side * element_bytes;
    const unsigned long long fitted = fits_grid_band_rows(grid, tile_bytes);
    const unsigned long long band_rows = (fitted != 0ULL) ? fitted : 1ULL;
    unsigned char *const held = (unsigned char *)platform_cell_taken(
        (band_rows * row_bytes) + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int ok = FITS_CHECK(held != EMBED_NULL, &held, error, ENGINE_ERROR_RESOURCE);
    const unsigned long long rows = grid->outer * grid->rows;
    unsigned long long held_first = 0ULL;
    unsigned long long held_rows = 0ULL;
    for (unsigned long long at = 0ULL; ok && (at < rows); at += 1ULL)
    {
        // the rows of every plane lie one after another in the file, and a band thus runs on across planes
        if ((at - held_first) >= held_rows)
        {
            held_first = at;
            held_rows = ((rows - at) < band_rows) ? (rows - at) : band_rows;
            ok = FITS_CHECK(fits_fetch(source, grid->data_at + (at * row_bytes), held_rows * row_bytes, held), grid,
                            error, ENGINE_ERROR_RESOURCE);
            *crc = ok ? zip_crc32_continue(*crc, held, held_rows * row_bytes) : *crc;
        }
        const unsigned char *const row = held + ((at - held_first) * row_bytes);
        const unsigned long long band = (at % grid->rows) / grid->side;
        for (unsigned long long across = 0ULL; ok && (across < grid->tiles_x); across += 1ULL)
        {
            const unsigned long long tile = (band * grid->tiles_x) + across;
            const unsigned long long first = across * grid->side;
            const unsigned long long width =
                ((grid->columns - first) < grid->side) ? (grid->columns - first) : grid->side;
            const unsigned char *const piece = row + (first * element_bytes);
            unsigned char *const value = values + (tile * element_bytes);
            if (kinds[tile] == FITS_GRID_UNSEEN)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = value, .src = piece, .bytes = element_bytes);
                kinds[tile] = FITS_GRID_CONSTANT;
            }
            for (unsigned long long element = 0ULL; (kinds[tile] == FITS_GRID_CONSTANT) && (element < width);
                 element += 1ULL)
            {
                kinds[tile] = fits_same_element(piece + (element * element_bytes), value, element_bytes)
                                  ? FITS_GRID_CONSTANT
                                  : FITS_GRID_CRYSTAL;
            }
        }
    }
    platform_cell_released(held, platform_place_g_program_owner);
    // a tile the rows never met is a grid larger than its image
    for (unsigned long long tile = 0ULL; ok && (tile < tiles); tile += 1ULL)
    {
        ok = FITS_CHECK(kinds[tile] != FITS_GRID_UNSEEN, grid, error, ENGINE_ERROR_LOGIC);
    }
    return ok;
}

// The side bytes of `count` leaves in file order: the file less every hole. The first leaf's bytes open with its tile
// record and go on with that file. Each other leaf's bytes are its record alone. The file's CRC-32 runs over its
// bytes in order. `held` is the stored bytes of a lone hole that the caller read already, else EMBED_NULL. A hole with
// none comes from the file again in blocks
static unsigned int fits_side_built(const FitsSource *source, const FitsLeaf *leaves, unsigned long long count,
                                    unsigned char *kinds, unsigned long long records, const FitsRegion *holes,
                                    const unsigned char *held, EngineSideBytes *side, EngineError *error)
{
    unsigned long long removed = 0ULL;
    unsigned long long end = 0ULL;
    unsigned int ok = 1u;
    for (unsigned long long leaf = 0ULL; ok && (leaf < count); leaf += 1ULL)
    {
        for (unsigned long long hole = 0ULL; ok && (hole < leaves[leaf].holes); hole += 1ULL)
        {
            const FitsRegion *const region = &holes[leaves[leaf].holes_at + hole];
            // every hole lies in the file, after the one before it
            ok = (region->offset >= end) && (region->offset <= source->length) &&
                 (region->bytes <= (source->length - region->offset));
            end = region->offset + region->bytes;
            removed += region->bytes;
        }
    }
    if (!FITS_CHECK(ok, holes, error, ENGINE_ERROR_LOGIC) ||
        !fits_side_taken(source, records + (source->length - removed), count, side, error))
    {
        return 0u;
    }
    // bytes the caller holds need no second read, and no block to read them into
    const unsigned int lone = (count == 1ULL) && (leaves[0].holes == 1ULL) && (held != EMBED_NULL);
    unsigned char *const block =
        (lone != 0u) ? EMBED_NULL
                     : (unsigned char *)platform_cell_taken(FITS_CRC_BLOCK, platform_place_g_program_owner,
                                                            PLATFORM_TIER_TEMPORARY);
    ok = FITS_CHECK((lone != 0u) || (block != EMBED_NULL), &block, error, ENGINE_ERROR_RESOURCE);
    unsigned char *const bytes = side->bytes;
    // the first leaf's record leads the side bytes. A grid's record comes from the pass below, and so every record
    // goes in after it
    const unsigned long long first_record = leaves[0].rows + leaves[0].grid_bytes;
    unsigned long long written = first_record;
    unsigned long long crc = 0ULL;
    unsigned long long cursor = 0ULL;
    for (unsigned long long leaf = 0ULL; ok && (leaf < count); leaf += 1ULL)
    {
        for (unsigned long long hole = 0ULL; ok && (hole < leaves[leaf].holes); hole += 1ULL)
        {
            const FitsRegion *const region = &holes[leaves[leaf].holes_at + hole];
            const unsigned long long gap = region->offset - cursor;
            ok = FITS_CHECK(fits_fetch(source, cursor, gap, bytes + written), side, error, ENGINE_ERROR_RESOURCE);
            crc = zip_crc32_continue(crc, bytes + written, gap);
            written += gap;
            crc = (lone != 0u) ? zip_crc32_continue(crc, held, region->bytes) : crc;
            // a grid's image goes a band of rows at a time, and the same read finds its constant tiles and the CRC-32
            FitsGrid grid;
            const unsigned int gridded =
                (leaves[leaf].grid != 0ULL) && fits_grid_shape(&leaves[leaf].lattice, leaves[leaf].grid, &grid);
            ok = ok && ((leaves[leaf].grid == 0ULL) ||
                        (FITS_CHECK(gridded, &leaves[leaf], error, ENGINE_ERROR_REQUEST) &&
                         fits_grid_scanned(source, &grid, kinds + leaves[leaf].kinds_at, &crc, error)));
            for (unsigned long long at = 0ULL; ok && (lone == 0u) && (gridded == 0u) && (at < region->bytes);
                 at += FITS_CRC_BLOCK)
            {
                const unsigned long long piece =
                    ((region->bytes - at) < FITS_CRC_BLOCK) ? (region->bytes - at) : FITS_CRC_BLOCK;
                ok = FITS_CHECK(fits_fetch(source, region->offset + at, piece, block), side, error,
                                ENGINE_ERROR_RESOURCE);
                crc = zip_crc32_continue(crc, block, piece);
            }
            cursor = region->offset + region->bytes;
        }
    }
    const unsigned long long rest = source->length - cursor;
    ok = ok && FITS_CHECK(fits_fetch(source, cursor, rest, bytes + written), side, error, ENGINE_ERROR_RESOURCE);
    crc = zip_crc32_continue(crc, bytes + written, rest);
    written += rest;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes, .src = kinds + leaves[0].kinds_at,
               .bytes = (embed_word)first_record);
    side->byte_start[1] = written;
    for (unsigned long long leaf = 1ULL; leaf < count; leaf += 1ULL)
    {
        const unsigned long long record = leaves[leaf].rows + leaves[leaf].grid_bytes;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = bytes + written, .src = kinds + leaves[leaf].kinds_at,
                   .bytes = (embed_word)record);
        written += record;
        side->byte_start[leaf + 1ULL] = written;
    }
    ok = ok && FITS_CHECK(written == (records + (source->length - removed)), side, error, ENGINE_ERROR_LOGIC);
    for (unsigned long long leaf = 0ULL; leaf < count; leaf += 1ULL)
    {
        const FitsLeaf *const one = &leaves[leaf];
        side->pixel_at[leaf] = (one->rows != 0ULL) ? one->unit.data_at : one->lattice.at;
        // the count plus one marks a tiled leaf, whose record leads its bytes, and the grid bit with its record's
        // bytes a grid leaf. 0 marks any other
        side->pixel_stored[leaf] = (one->grid_bytes != 0ULL) ? (FITS_STORED_GRID | one->grid_bytes)
                                   : (one->rows != 0ULL)     ? (one->rows + 1ULL)
                                                             : 0ULL;
        side->member_crc[leaf] = crc;
    }
    platform_cell_released(block, platform_place_g_program_owner);
    if (!ok)
    {
        fits_side_release(side);
    }
    return ok;
}

// The kinds and holes of `count` leaves, in cells the call takes: a byte per tile and a hole per tile or run. A tiled
// leaf's tiles decode into a cell of its image to find which the coder writes again. `rows` of each leaf counts its
// tiles, 0 for a run
static unsigned int fits_leaves_marked(const FitsSource *source, FitsLeaf *leaves, unsigned long long count,
                                       unsigned char **kinds, unsigned long long *records, FitsRegion **holes,
                                       EngineError *error)
{
    unsigned long long regions = 0ULL;
    *records = 0ULL;
    for (unsigned long long leaf = 0ULL; leaf < count; leaf += 1ULL)
    {
        FitsLeaf *const one = &leaves[leaf];
        one->rows = (one->lattice.form == FITS_FORM_TILED) ? fits_tiled_rows(&one->unit) : 0ULL;
        // A grid's record is its head and a kind and an element for each tile; the side bytes' pass fills it. An
        // image a grid does not fit, tile-compressed or of one axis, stays whole as an image under the budget does
        FitsGrid grid;
        const unsigned int gridded = (one->grid != 0ULL) && fits_grid_shape(&one->lattice, one->grid, &grid);
        one->grid = (gridded != 0u) ? one->grid : 0ULL;
        one->grid_bytes = (gridded != 0u) ? fits_grid_record_bytes(&grid) : 0ULL;
        one->kinds_at = *records;
        one->holes_at = regions;
        one->holes = 0ULL;
        *records += one->rows + one->grid_bytes;
        regions += (one->rows != 0ULL) ? one->rows : 1ULL;
    }
    *kinds =
        (unsigned char *)platform_cell_taken(*records + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    *holes = (FitsRegion *)platform_cell_taken((regions * EMBED_SIZEOF(FitsRegion)) + 1ULL,
                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int ok = FITS_CHECK((*kinds != EMBED_NULL) && (*holes != EMBED_NULL), kinds, error, ENGINE_ERROR_RESOURCE);
    for (unsigned long long leaf = 0ULL; ok && (leaf < count); leaf += 1ULL)
    {
        FitsLeaf *const one = &leaves[leaf];
        if ((one->lattice.form == FITS_FORM_TILED) && (one->rows == 0ULL))
        {
            ok = FITS_CHECK(0, one, error, ENGINE_ERROR_LOGIC);
            break;
        }
        if (one->rows == 0ULL)
        {
            (*holes)[one->holes_at].offset = one->lattice.at;
            (*holes)[one->holes_at].bytes = one->lattice.bytes;
            one->holes = 1ULL;
            continue;
        }
        unsigned char *const image = (unsigned char *)platform_cell_taken(
            one->lattice.bytes + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        ok = FITS_CHECK(image != EMBED_NULL, &image, error, ENGINE_ERROR_RESOURCE);
        const long long got = ok ? fits_tiled_decoded(source, &one->unit, &one->lattice.extent, one->lattice.flip,
                                                      image, one->lattice.bytes, *kinds + one->kinds_at,
                                                      *holes + one->holes_at, &one->holes, error)
                                 : -1LL;
        ok = ok && (got == (long long)one->lattice.bytes);
        platform_cell_released(image, platform_place_g_program_owner);
    }
    return ok;
}

static void fits_marks_release(unsigned char *kinds, FitsRegion *holes)
{
    platform_cell_released(holes, platform_place_g_program_owner);
    platform_cell_released(kinds, platform_place_g_program_owner);
}

long fits_describe(const EngineDescribeRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL) || (request->extent == EMBED_NULL))
    {
        return -1L;
    }
    FitsSource source;
    FitsUnit unit;
    FitsLattice lattice;
    if (!fits_file_source(request->path, request->tools, &source, request->error) ||
        !fits_resolve(&source, request->member, &unit, &lattice, request->error))
    {
        return -1L;
    }
    *request->extent = lattice.extent;
    return 0L;
}

long long fits_read(const EngineArrayRead *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL) || (request->extent == EMBED_NULL))
    {
        return -1LL;
    }
    FitsSource source;
    FitsLeaf leaf;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &leaf, .bytes = EMBED_SIZEOF(leaf), .val = 0);
    if (!fits_file_source(request->path, request->tools, &source, request->error) ||
        !fits_resolve(&source, request->member, &leaf.unit, &leaf.lattice, request->error))
    {
        return -1LL;
    }
    const EngineArrayExtent extent = leaf.lattice.extent;
    const unsigned int flip = leaf.lattice.flip;
    unsigned long long row_bytes = extent.element_bytes;
    unsigned int sized = 1u;
    for (unsigned int axis = 1u; axis < extent.rank; axis += 1u)
    {
        sized &= fits_multiply(row_bytes, extent.sizes[axis], &row_bytes);
    }
    const unsigned int agrees = sized && fits_same_extent(&extent, request->extent) &&
                                (request->first <= request->end) && (request->end <= extent.sizes[0]);
    const unsigned long long count = (agrees != 0u) ? (request->end - request->first) : 0ULL;
    unsigned long long wanted = 0ULL;
    unsigned long long image_bytes = 0ULL;
    // the side bytes hold the file less the whole image. A read that takes them thus takes the whole image
    const unsigned int whole = (request->first == 0ULL) && (request->end == extent.sizes[0]);
    if (!FITS_CHECK((agrees != 0u) && fits_multiply(count, row_bytes, &wanted) && (wanted <= request->out_capacity) &&
                        fits_multiply(extent.sizes[0], row_bytes, &image_bytes) &&
                        ((request->side == EMBED_NULL) || (whole != 0u)),
                    request, request->error, ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    unsigned char *const out = request->out;
    unsigned char *kinds = EMBED_NULL;
    FitsRegion *holes = EMBED_NULL;
    unsigned long long records = 0ULL;
    unsigned int ok = 1u;
    if (leaf.lattice.form == FITS_FORM_TILED)
    {
        // the tiles give the whole image; a read of some planes takes them from it. The side bytes take the tiles'
        // record and holes from the same decode
        leaf.rows = fits_tiled_rows(&leaf.unit);
        records = leaf.rows;
        unsigned char *const image =
            (whole != 0u) ? out
                          : (unsigned char *)platform_cell_taken(image_bytes + 1ULL, platform_place_g_program_owner,
                                                                 PLATFORM_TIER_TEMPORARY);
        if (request->side != EMBED_NULL)
        {
            kinds = (unsigned char *)platform_cell_taken(records + 1ULL, platform_place_g_program_owner,
                                                         PLATFORM_TIER_TEMPORARY);
            holes = (FitsRegion *)platform_cell_taken((records * EMBED_SIZEOF(FitsRegion)) + 1ULL,
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        }
        ok = FITS_CHECK((image != EMBED_NULL) && (records != 0ULL) &&
                            ((request->side == EMBED_NULL) || ((kinds != EMBED_NULL) && (holes != EMBED_NULL))),
                        &image, request->error, ENGINE_ERROR_RESOURCE);
        const long long got = ok ? fits_tiled_decoded(&source, &leaf.unit, &extent, flip, image, image_bytes, kinds,
                                                      holes, &leaf.holes, request->error)
                                 : -1LL;
        ok = ok && (got == (long long)image_bytes);
        if ((whole == 0u) && (image != EMBED_NULL))
        {
            if (ok)
            {
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = image + (request->first * row_bytes),
                           .bytes = (embed_word)wanted);
            }
            platform_cell_released(image, platform_place_g_program_owner);
        }
        // the decode lets the tiles' streams go, and the CRC-32 reads them from the file again
        ok = ok && ((request->side == EMBED_NULL) || fits_side_built(&source, &leaf, 1ULL, kinds, records, holes,
                                                                     EMBED_NULL, request->side, request->error));
    }
    else
    {
        ok = FITS_CHECK((image_bytes == leaf.lattice.bytes) &&
                            fits_fetch(&source, leaf.lattice.at + (request->first * row_bytes), wanted, out),
                        out, request->error, ENGINE_ERROR_RESOURCE);
        if (ok && (request->side != EMBED_NULL))
        {
            kinds = (unsigned char *)platform_cell_taken(1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            holes = (FitsRegion *)platform_cell_taken(EMBED_SIZEOF(FitsRegion), platform_place_g_program_owner,
                                                      PLATFORM_TIER_TEMPORARY);
            ok = FITS_CHECK((kinds != EMBED_NULL) && (holes != EMBED_NULL), &kinds, request->error,
                            ENGINE_ERROR_RESOURCE);
            if (ok)
            {
                holes[0].offset = leaf.lattice.at;
                holes[0].bytes = leaf.lattice.bytes;
                leaf.holes = 1ULL;
            }
        }
        // the run as the file stores it, before the turn, gives the file's CRC-32 with no second read
        ok = ok && ((request->side == EMBED_NULL) ||
                    fits_side_built(&source, &leaf, 1ULL, kinds, records, holes, out, request->side, request->error));
        if (ok)
        {
            fits_turn(out, wanted, extent.element_bytes, flip, 0u);
        }
    }
    fits_marks_release(kinds, holes);
    return ok ? (long long)wanted : -1LL;
}

long fits_images(const FitsImagesRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL) || (request->count == EMBED_NULL))
    {
        return -1L;
    }
    FitsSource source;
    *request->count = 0ULL;
    if (!fits_file_source(request->path, request->tools, &source, request->error))
    {
        return -1L;
    }
    // the walk ends as fits_resolve's does: at the end of the file, or at bytes after the first unit that form none
    unsigned long long at = 0ULL;
    for (unsigned long long place = 0ULL; at < source.length; place += 1ULL)
    {
        FitsUnit found;
        FitsLattice lattice;
        if (!fits_unit(&source, at, &found))
        {
            break;
        }
        if (fits_lattice(&found, &lattice) && ((lattice.form == FITS_FORM_IMAGE) || (lattice.form == FITS_FORM_TILED)))
        {
            if ((request->places != EMBED_NULL) && (*request->count < request->capacity))
            {
                request->places[*request->count] = place;
            }
            *request->count += 1ULL;
        }
        at = found.next_at;
    }
    return 0L;
}

long fits_shard_side(const FitsShardRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL) || (request->side == EMBED_NULL))
    {
        return -1L;
    }
    EngineError *const error = request->error;
    FitsSource source;
    if (!fits_file_source(request->path, request->tools, &source, error) ||
        !FITS_CHECK((request->places != EMBED_NULL) && (request->count != 0ULL), request, error, ENGINE_ERROR_REQUEST))
    {
        return -1L;
    }
    FitsLeaf *const leaves = (FitsLeaf *)platform_cell_cleared((embed_word)request->count + 1u, EMBED_SIZEOF(FitsLeaf),
                                                               platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int ok = FITS_CHECK(leaves != EMBED_NULL, &leaves, error, ENGINE_ERROR_RESOURCE);
    // each place names an image unit, in file order
    unsigned long long at = 0ULL;
    unsigned long long found = 0ULL;
    for (unsigned long long place = 0ULL; ok && (found < request->count) && (at < source.length); place += 1ULL)
    {
        FitsUnit unit;
        if (!fits_unit(&source, at, &unit))
        {
            break;
        }
        if (place == request->places[found])
        {
            FitsLeaf *const one = &leaves[found];
            one->unit = unit;
            one->grid = (request->sides != EMBED_NULL) ? request->sides[found] : 0ULL;
            ok = FITS_CHECK(fits_lattice(&unit, &one->lattice) &&
                                ((one->lattice.form == FITS_FORM_IMAGE) || (one->lattice.form == FITS_FORM_TILED)),
                            &unit, error, ENGINE_ERROR_REQUEST);
            found += 1ULL;
        }
        at = unit.next_at;
    }
    ok = ok && FITS_CHECK(found == request->count, request, error, ENGINE_ERROR_REQUEST);
    unsigned char *kinds = EMBED_NULL;
    FitsRegion *holes = EMBED_NULL;
    unsigned long long records = 0ULL;
    ok = ok && fits_leaves_marked(&source, leaves, request->count, &kinds, &records, &holes, error) &&
         fits_side_built(&source, leaves, request->count, kinds, records, holes, EMBED_NULL, request->side, error);
    fits_marks_release(kinds, holes);
    platform_cell_released(leaves, platform_place_g_program_owner);
    return ok ? 0L : -1L;
}

long fits_shard_begun(FitsShardWriter *writer, const EngineSideBytes *side, unsigned char *out,
                      unsigned long long capacity, FitsShardSink sink, void *context, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = writer, .bytes = EMBED_SIZEOF(*writer), .val = 0);
    if (!FITS_CHECK((side != EMBED_NULL) && (side->leaves != 0ULL) &&
                        ((out == EMBED_NULL) || (side->member_bytes[0] <= capacity)),
                    side, error, ENGINE_ERROR_REQUEST))
    {
        return -1L;
    }
    // the first leaf opens with its record, of its tiles or its grid, and the file less every hole follows it
    const unsigned long long records = fits_stored_records(side->pixel_stored[0]);
    const unsigned long long first = side->byte_start[1] - side->byte_start[0];
    if (!FITS_CHECK(records <= first, side, error, ENGINE_ERROR_REQUEST))
    {
        return -1L;
    }
    writer->side = side;
    writer->out = out;
    writer->sink = (out == EMBED_NULL) ? sink : EMBED_NULL;
    writer->context = context;
    writer->literal = side->bytes + side->byte_start[0] + records;
    writer->literal_bytes = first - records;
    writer->whole = side->member_bytes[0];
    return 0L;
}

// The unit of the leaf whose lattice lies at `target` with `slice_bytes`. The walk starts at the writer's last unit,
// and `source` holds the file's bytes up to the lattice
static unsigned int fits_shard_walked(FitsShardWriter *writer, const FitsSource *source, unsigned long long target,
                                      unsigned long long slice_bytes, unsigned int tiled, FitsUnit *unit,
                                      FitsLattice *lattice)
{
    unsigned int walked = 0u;
    while ((walked == 0u) && (writer->walk_at <= target) && (writer->walk_at < writer->whole) &&
           fits_unit(source, writer->walk_at, unit))
    {
        walked = (fits_lattice(unit, lattice) && (lattice->at == target) && (lattice->bytes == slice_bytes) &&
                  ((lattice->form == FITS_FORM_TILED) == (tiled != 0u)))
                     ? 1u
                     : 0u;
        writer->walk_at = unit->next_at;
    }
    return walked;
}

long fits_shard_leaf(FitsShardWriter *writer, const unsigned char *slice, unsigned long long slice_bytes,
                     EngineError *error)
{
    const EngineSideBytes *const side = writer->side;
    const unsigned long long leaf = writer->leaf;
    if (!FITS_CHECK((side != EMBED_NULL) && (slice != EMBED_NULL) && (leaf < side->leaves), writer, error,
                    ENGINE_ERROR_REQUEST))
    {
        return -1L;
    }
    const unsigned long long file_at = writer->file_at;
    const unsigned long long target = side->pixel_at[leaf];
    const unsigned long long stored = side->pixel_stored[leaf];
    const unsigned int tiled = ((stored != 0ULL) && ((stored & FITS_STORED_GRID) == 0ULL)) ? 1u : 0u;
    const unsigned long long records = fits_stored_records(stored);
    const unsigned long long gap = target - file_at;
    // a grid leaf comes a tile at a time, through fits_shard_grid
    if (!FITS_CHECK(((stored & FITS_STORED_GRID) == 0ULL) && (target >= file_at) && (target <= writer->whole) &&
                        (gap <= (writer->literal_bytes - writer->literal_at)) &&
                        (records <= (side->byte_start[leaf + 1ULL] - side->byte_start[leaf])) &&
                        // a plain run lies in the file, where a tiled image decodes to more bytes than its tiles
                        ((tiled != 0u) || (slice_bytes <= (writer->whole - target))),
                    side, error, ENGINE_ERROR_LOGIC))
    {
        return -1L;
    }
    const unsigned char *const gap_bytes = writer->literal + writer->literal_at;
    FitsUnit unit;
    FitsLattice lattice;
    unsigned int ok = 1u;
    // A run's span is the gap and the run, and the walk reads them both, since the lattice may be the header itself.
    // A tiled unit's header lies in the gap, which the side bytes hold as the file does. Its span then reaches to the
    // end of its data, which the walk gives
    unsigned long long span = gap + slice_bytes;
    if (tiled != 0u)
    {
        const FitsSource before = {EMBED_NULL, EMBED_NULL, gap_bytes, writer->whole, file_at, gap};
        ok = FITS_CHECK(fits_shard_walked(writer, &before, target, slice_bytes, tiled, &unit, &lattice) &&
                            ((unit.data_at + unit.data_bytes) <= writer->whole),
                        side, error, ENGINE_ERROR_LOGIC);
        span = ok ? ((unit.data_at + unit.data_bytes) - file_at) : 0ULL;
    }
    unsigned char *const window =
        !ok ? EMBED_NULL
        : (writer->out != EMBED_NULL)
            ? (writer->out + file_at)
            : (unsigned char *)platform_cell_taken((embed_word)span + 1u, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    ok = ok && FITS_CHECK(window != EMBED_NULL, &window, error, ENGINE_ERROR_RESOURCE);
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = window, .src = gap_bytes, .bytes = (embed_word)gap);
        writer->literal_at += gap;
    }
    unsigned long long end = target;
    if (ok && (tiled == 0u))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = window + gap, .src = slice, .bytes = (embed_word)slice_bytes);
        const FitsSource spanned = {EMBED_NULL, EMBED_NULL, window, writer->whole, file_at, span};
        ok = FITS_CHECK(fits_shard_walked(writer, &spanned, target, slice_bytes, tiled, &unit, &lattice), side, error,
                        ENGINE_ERROR_LOGIC);
        if (ok)
        {
            fits_turn(window + gap, slice_bytes, lattice.extent.element_bytes, lattice.flip, 1u);
            end = target + slice_bytes;
        }
    }
    else if (ok)
    {
        ok = fits_tiled_written(side->bytes + side->byte_start[leaf], &unit, &lattice.extent, lattice.flip, slice,
                                slice_bytes, window, file_at, file_at + span, writer->literal, writer->literal_bytes,
                                &end, &writer->literal_at, error);
    }
    // The bytes up to the end of the leaf are the file's for good. A writer with no whole file lets them go, and so
    // its CRC-32 takes them now. A caller that holds the whole file checks it whole
    if (ok)
    {
        writer->crc = (writer->out == EMBED_NULL) ? zip_crc32_continue(writer->crc, window, end - file_at) : 0ULL;
        ok = (writer->sink == EMBED_NULL) || writer->sink(writer->context, file_at, window, end - file_at);
        writer->file_at = end;
        writer->leaf = leaf + 1ULL;
    }
    if (writer->out == EMBED_NULL)
    {
        platform_cell_released(window, platform_place_g_program_owner);
    }
    return ok ? 0L : -1L;
}

// The place of `tile` in its grid: its first row and column, and its rows and columns
static void fits_grid_tile_place(const FitsGrid *grid, unsigned long long tile, unsigned long long *row,
                                 unsigned long long *column, unsigned long long *rows, unsigned long long *columns)
{
    *row = (tile / grid->tiles_x) * grid->side;
    *column = (tile % grid->tiles_x) * grid->side;
    *rows = ((grid->rows - *row) < grid->side) ? (grid->rows - *row) : grid->side;
    *columns = ((grid->columns - *column) < grid->side) ? (grid->columns - *column) : grid->side;
}

void fits_grid_tile_extent(const FitsGrid *grid, unsigned long long tile, EngineArrayExtent *extent,
                           unsigned long long *bytes)
{
    unsigned long long row = 0ULL;
    unsigned long long column = 0ULL;
    unsigned long long rows = 0ULL;
    unsigned long long columns = 0ULL;
    fits_grid_tile_place(grid, tile, &row, &column, &rows, &columns);
    *extent = grid->extent;
    extent->sizes[extent->rank - 2u] = rows;
    extent->sizes[extent->rank - 1u] = columns;
    *bytes = grid->outer * rows * columns * grid->extent.element_bytes;
}

long fits_grid_tile_read(const FitsGrid *grid, const char *path, const EngineIngestTools *tools,
                         unsigned long long tile, unsigned char *out, EngineError *error)
{
    FitsSource source;
    if (!FITS_CHECK((grid != EMBED_NULL) && (out != EMBED_NULL) && (tile < (grid->tiles_y * grid->tiles_x)), grid,
                    error, ENGINE_ERROR_REQUEST) ||
        !fits_file_source(path, tools, &source, error))
    {
        return -1L;
    }
    unsigned long long row = 0ULL;
    unsigned long long column = 0ULL;
    unsigned long long rows = 0ULL;
    unsigned long long columns = 0ULL;
    fits_grid_tile_place(grid, tile, &row, &column, &rows, &columns);
    const unsigned long long element_bytes = grid->extent.element_bytes;
    const unsigned long long piece = columns * element_bytes;
    const unsigned long long row_bytes = grid->columns * element_bytes;
    // The tile's rows come in bands of whole rows of the image, and the tile's piece of each row goes out. A row over
    // the band's bytes comes as the tile's piece alone.
    //
    // A whole tile's bytes set the band, and an edge tile of a few columns uses the same band: the budget holds it
    const unsigned long long band_rows =
        fits_grid_band_rows(grid, (grid->outer * grid->side * grid->side * element_bytes) / FITS_GRID_BAND_SHARE);
    unsigned char *const held =
        (band_rows != 0ULL)
            ? (unsigned char *)platform_cell_taken((band_rows * row_bytes) + 1ULL, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    unsigned int ok = FITS_CHECK((band_rows == 0ULL) || (held != EMBED_NULL), &held, error, ENGINE_ERROR_RESOURCE);
    unsigned long long into = 0ULL;
    // each row of the tile is a range of the file, in the order of the axes above y, then y
    for (unsigned long long plane = 0ULL; ok && (plane < grid->outer); plane += 1ULL)
    {
        for (unsigned long long at = 0ULL; ok && (at < rows);)
        {
            const unsigned long long line = (plane * grid->rows) + row + at;
            const unsigned long long take =
                (band_rows == 0ULL) ? 1ULL : (((rows - at) < band_rows) ? (rows - at) : band_rows);
            if (held == EMBED_NULL)
            {
                ok = FITS_CHECK(fits_fetch(&source, grid->data_at + (((line * grid->columns) + column) * element_bytes),
                                           piece, out + into),
                                grid, error, ENGINE_ERROR_RESOURCE);
                into += piece;
            }
            else
            {
                ok = FITS_CHECK(fits_fetch(&source, grid->data_at + (line * row_bytes), take * row_bytes, held), grid,
                                error, ENGINE_ERROR_RESOURCE);
                for (unsigned long long one = 0ULL; ok && (one < take); one += 1ULL)
                {
                    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + into,
                               .src = held + (one * row_bytes) + (column * element_bytes), .bytes = (embed_word)piece);
                    into += piece;
                }
            }
            at += take;
        }
    }
    platform_cell_released(held, platform_place_g_program_owner);
    if (ok)
    {
        fits_turn(out, into, grid->extent.element_bytes, grid->flip, 0u);
    }
    return ok ? 0L : -1L;
}

long fits_shard_grid(FitsShardWriter *writer, EngineError *error)
{
    const EngineSideBytes *const side = writer->side;
    const unsigned long long leaf = writer->leaf;
    unsigned long long tiles = 0ULL;
    const unsigned char *const record = fits_grid_record(side, leaf, &tiles);
    if (!FITS_CHECK((record != EMBED_NULL) && (writer->out == EMBED_NULL) && (writer->piece_crc == EMBED_NULL), writer,
                    error, ENGINE_ERROR_REQUEST))
    {
        return -1L;
    }
    const unsigned long long file_at = writer->file_at;
    const unsigned long long target = side->pixel_at[leaf];
    const unsigned long long gap = target - file_at;
    FitsUnit unit;
    FitsLattice lattice;
    // the image's header lies in the gap, which the side bytes hold as the file does
    const unsigned char *const gap_bytes = writer->literal + writer->literal_at;
    const FitsSource before = {EMBED_NULL, EMBED_NULL, gap_bytes, writer->whole, file_at, gap};
    unsigned int ok = FITS_CHECK(
        (target >= file_at) && (gap <= (writer->literal_bytes - writer->literal_at)) &&
            fits_shard_walked(writer, &before, target,
                              EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record + 8u, .width = MMGR_ENDIAN_64),
                              0u, &unit, &lattice) &&
            fits_grid_shape(&lattice,
                            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = record, .width = MMGR_ENDIAN_64),
                            &writer->grid) &&
            ((writer->grid.tiles_y * writer->grid.tiles_x) == tiles) &&
            (fits_stored_records(side->pixel_stored[leaf]) == fits_grid_record_bytes(&writer->grid)) &&
            ((target + writer->grid.data_bytes) <= writer->whole),
        side, error, ENGINE_ERROR_LOGIC);
    if (!ok)
    {
        return -1L;
    }
    writer->grid.kinds = record + FITS_GRID_HEAD;
    writer->grid.values = writer->grid.kinds + tiles;
    // each row of each tile has a CRC-32 of its own, which the last tile folds in the file's order
    const unsigned long long pieces = writer->grid.outer * writer->grid.rows * writer->grid.tiles_x;
    // The ingest begins and ends the writer within its call. It outlasts this call, and so it is on the persistent tier
    writer->piece_crc = (unsigned long long *)platform_cell_cleared(
        pieces + 1ULL, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    ok = FITS_CHECK(writer->piece_crc != EMBED_NULL, &writer->piece_crc, error, ENGINE_ERROR_RESOURCE) &&
         ((writer->sink == EMBED_NULL) || writer->sink(writer->context, file_at, gap_bytes, gap));
    writer->crc = zip_crc32_continue(writer->crc, gap_bytes, gap);
    writer->literal_at += gap;
    writer->file_at = target;
    writer->tile = 0ULL;
    return ok ? 0L : -1L;
}

long fits_shard_tile(FitsShardWriter *writer, unsigned char *elements, unsigned long long element_count,
                     EngineError *error)
{
    const FitsGrid *const grid = &writer->grid;
    const unsigned long long tile = writer->tile;
    const unsigned long long tiles = grid->tiles_y * grid->tiles_x;
    unsigned long long row = 0ULL;
    unsigned long long column = 0ULL;
    unsigned long long rows = 0ULL;
    unsigned long long columns = 0ULL;
    if (tile < tiles)
    {
        fits_grid_tile_place(grid, tile, &row, &column, &rows, &columns);
    }
    // a crystal's tile gives the tile's bytes exactly, and a constant tile none
    if (!FITS_CHECK((writer->piece_crc != EMBED_NULL) && (tile < tiles) &&
                        ((elements == EMBED_NULL) == (grid->kinds[tile] == FITS_GRID_CONSTANT)) &&
                        ((elements == EMBED_NULL) ||
                         (element_count == (grid->outer * rows * columns * grid->extent.element_bytes))),
                    writer, error, ENGINE_ERROR_REQUEST))
    {
        return -1L;
    }
    const unsigned int element_bytes = grid->extent.element_bytes;
    const unsigned long long piece = columns * element_bytes;
    // every row of a constant tile is its element over and over, in the file's words already
    unsigned char *const constant =
        (elements == EMBED_NULL) ? (unsigned char *)platform_cell_taken(piece + 1ULL, platform_place_g_program_owner,
                                                                        PLATFORM_TIER_TEMPORARY)
                                 : EMBED_NULL;
    unsigned int ok =
        FITS_CHECK((elements != EMBED_NULL) || (constant != EMBED_NULL), &constant, error, ENGINE_ERROR_RESOURCE);
    for (unsigned long long at = 0ULL; ok && (constant != EMBED_NULL) && (at < columns); at += 1ULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = constant + (at * element_bytes),
                   .src = grid->values + (tile * element_bytes), .bytes = element_bytes);
    }
    if (ok && (elements != EMBED_NULL))
    {
        fits_turn(elements, grid->outer * rows * piece, element_bytes, grid->flip, 1u);
    }
    const unsigned long long across = tile % grid->tiles_x;
    unsigned long long from = 0ULL;
    for (unsigned long long plane = 0ULL; ok && (plane < grid->outer); plane += 1ULL)
    {
        for (unsigned long long at = 0ULL; ok && (at < rows); at += 1ULL)
        {
            const unsigned long long line = (plane * grid->rows) + row + at;
            const unsigned char *const bytes = (constant != EMBED_NULL) ? constant : (elements + from);
            writer->piece_crc[(line * grid->tiles_x) + across] = zip_crc32(bytes, piece);
            ok = (writer->sink == EMBED_NULL) ||
                 writer->sink(writer->context, grid->data_at + (((line * grid->columns) + column) * element_bytes),
                              bytes, piece);
            from += piece;
        }
    }
    platform_cell_released(constant, platform_place_g_program_owner);
    writer->tile = tile + 1ULL;
    if (ok && (writer->tile == tiles))
    {
        // the rows' pieces in the file's order: each row across its tiles, the rows in turn
        const unsigned long long lines = grid->outer * grid->rows;
        for (unsigned long long line = 0ULL; line < lines; line += 1ULL)
        {
            for (unsigned long long over = 0ULL; over < grid->tiles_x; over += 1ULL)
            {
                const unsigned long long first = over * grid->side;
                const unsigned long long width =
                    ((grid->columns - first) < grid->side) ? (grid->columns - first) : grid->side;
                writer->crc = zip_crc32_combined(writer->crc, writer->piece_crc[(line * grid->tiles_x) + over],
                                                 width * element_bytes);
            }
        }
        platform_cell_released(writer->piece_crc, platform_place_g_program_owner);
        writer->piece_crc = EMBED_NULL;
        writer->file_at = grid->data_at + grid->data_bytes;
        writer->leaf += 1ULL;
    }
    return ok ? 0L : -1L;
}

void fits_shard_released(FitsShardWriter *writer)
{
    platform_cell_released(writer->piece_crc, platform_place_g_program_owner);
    writer->piece_crc = EMBED_NULL;
}

long long fits_shard_ended(FitsShardWriter *writer, EngineError *error)
{
    const EngineSideBytes *const side = writer->side;
    const unsigned long long rest = (side != EMBED_NULL) ? (writer->whole - writer->file_at) : 0ULL;
    if (!FITS_CHECK((side != EMBED_NULL) && (writer->leaf == side->leaves) && (writer->piece_crc == EMBED_NULL) &&
                        ((writer->literal_at + rest) == writer->literal_bytes),
                    writer, error, ENGINE_ERROR_LOGIC))
    {
        return -1LL;
    }
    const unsigned char *const tail = writer->literal + writer->literal_at;
    writer->file_at = writer->whole;
    if (writer->out != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = writer->out + (writer->whole - rest), .src = tail,
                   .bytes = (embed_word)rest);
        return (long long)writer->whole;
    }
    // the file comes back byte for byte only where its CRC-32 matches the CRC-32 that the read recorded
    writer->crc = zip_crc32_continue(writer->crc, tail, rest);
    return (((writer->sink == EMBED_NULL) || writer->sink(writer->context, writer->whole - rest, tail, rest)) &&
            FITS_CHECK(writer->crc == side->member_crc[0], &writer->crc, error, ENGINE_ERROR_LOGIC))
               ? (long long)writer->whole
               : -1LL;
}

long long fits_member_write(const EngineSideBytes *side, unsigned long long leaf, const unsigned char *pixels,
                            unsigned long long pixel_bytes, unsigned char *out, unsigned long long capacity,
                            EngineError *error)
{
    // a member of one leaf is the file of one lattice. A file of many is a shard's, whose writer takes a leaf at a time
    if (!FITS_CHECK((side != EMBED_NULL) && (out != EMBED_NULL) && (leaf == 0ULL) && (side->leaves == 1ULL), side,
                    error, ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    FitsShardWriter writer;
    return ((fits_shard_begun(&writer, side, out, capacity, EMBED_NULL, EMBED_NULL, error) == 0L) &&
            (fits_shard_leaf(&writer, pixels, pixel_bytes, error) == 0L))
               ? fits_shard_ended(&writer, error)
               : -1LL;
}
