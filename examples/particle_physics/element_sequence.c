// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// element_sequence.c: the words of a command line, the census of the signatures, and the rates of their sequence
#include "element_sequence.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../0_experimental/exact_zeta/zeta_shuffle.h"

// the digits of the longest atomic number
#define SEQUENCE_DIGITS 3u

unsigned int element_words(int count, char **words, unsigned int *numbers, unsigned int room)
{
    unsigned int found = 0u;
    for (int at = 1; (at < count) && (found < room); at += 1)
    {
        const char *const word = words[at];
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = word, .cap = length,
                                             .other = "0123456789", .other_cap = PLATFORM_TEXT_TO_TERMINATOR);
        unsigned int number = 0u;
        if ((length != 0u) && (digits == length))
        {
            const embed_word value = (length <= SEQUENCE_DIGITS)
                                         ? EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = word, .end = EMBED_NULL)
                                         : 0u;
            // Explicit cast of a number of three digits
            number = (value <= ELEMENT_COUNT) ? (unsigned int)value : 0u;
        }
        else
        {
            number = element_number(word);
        }
        if (number != 0u)
        {
            numbers[found] = number;
            found += 1u;
        }
    }
    return found;
}

void element_signature_put(VerbaLinea *line, ElementSignature signature)
{
    mmgr_line_ch(line, '(');
    mmgr_line_ch(line, element_kind_letter(signature.azimuthal));
    mmgr_line_ch(line, ',');
    mmgr_line_decimal(line, signature.population, 1u);
    mmgr_line_ch(line, ')');
}

void element_number_put(VerbaLinea *line, unsigned int number, unsigned int columns)
{
    char cell[ELEMENT_CELL];
    VerbaLinea words = mmgr_line_over(cell, ELEMENT_CELL);
    mmgr_line_decimal(&words, number, 1u);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

static int census_order(const void *left, const void *right)
{
    const ElementCensusRow *const one = (const ElementCensusRow *)left;
    const ElementCensusRow *const other = (const ElementCensusRow *)right;
    if (one->count != other->count)
    {
        return (one->count < other->count) ? -1 : 1;
    }
    return (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->text, .other = other->text,
                           .bytes = EMBED_SIZEOF(one->text));
}

unsigned int element_census(ElementCensusRow rows[ELEMENT_SIGNATURES])
{
    ElementCensusRow spare[ELEMENT_SIGNATURES];
    unsigned int count = 0u;
    for (unsigned int azimuthal = 0u; azimuthal < ELEMENT_KINDS; azimuthal += 1u)
    {
        for (unsigned int population = 1u; population <= (2u * ((2u * azimuthal) + 1u)); population += 1u)
        {
            ElementCensusRow *const row = &rows[count];
            *row = (ElementCensusRow){.signature = {.azimuthal = azimuthal, .population = population}};
            VerbaLinea words = mmgr_line_over(row->text, EMBED_SIZEOF(row->text));
            element_signature_put(&words, row->signature);
            (void)mmgr_line_finish(&words);
            for (unsigned int number = 1u; number <= ELEMENT_COUNT; number += 1u)
            {
                const ElementSignature signature = element_signature(number);
                row->count += ((signature.azimuthal == azimuthal) && (signature.population == population)) ? 1u : 0u;
            }
            count += (row->count != 0u) ? 1u : 0u;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = rows, .bytes = EMBED_SIZEOF(ElementCensusRow), .scratch = spare,
                     .count = count, .order = census_order);
    return count;
}

void element_sequence(const ElementCensusRow *rows, unsigned int count, unsigned char symbols[ELEMENT_COUNT])
{
    // the place of a signature in the census, by its kind and its population
    unsigned char places[ELEMENT_KINDS][(2u * ((2u * ELEMENT_KINDS) - 1u)) + 1u] = {{0u}};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // Explicit cast of a place below ELEMENT_SIGNATURES
        places[rows[at].signature.azimuthal][rows[at].signature.population] = (unsigned char)at;
    }
    for (unsigned int number = 1u; number <= ELEMENT_COUNT; number += 1u)
    {
        const ElementSignature signature = element_signature(number);
        symbols[number - 1u] = places[signature.azimuthal][signature.population];
    }
}

void element_rates(const unsigned char symbols[ELEMENT_COUNT], ElementRates *rates)
{
    unsigned int counts[ELEMENT_COUNT] = {0u};
    unsigned int pairs = 0u;
    for (unsigned int at = 0u; at < ELEMENT_COUNT; at += 1u)
    {
        counts[symbols[at]] += 1u;
    }
    for (unsigned int symbol = 0u; symbol < ELEMENT_COUNT; symbol += 1u)
    {
        pairs += (counts[symbol] != 0u) ? (counts[symbol] * (counts[symbol] - 1u)) : 0u;
    }
    rates->floor = (double)pairs / (double)(ELEMENT_COUNT * (ELEMENT_COUNT - 1u));
    rates->rates[0] = 0.0;
    for (unsigned int lag = 1u; lag <= ELEMENT_LAGS; lag += 1u)
    {
        rates->rates[lag] = (double)zeta_agreement(symbols, ELEMENT_COUNT, lag) / (double)(ELEMENT_COUNT - lag);
    }
}
