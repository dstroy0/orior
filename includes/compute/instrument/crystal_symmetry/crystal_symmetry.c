// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// crystal_symmetry.c: the terms of an operation one after the other, and the remainders of the moved coordinates
#include "crystal_symmetry.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"

#include "../crystal_deposit/crystal_text.h"

#define SYMMETRY_DIGITS "0123456789"
#define SYMMETRY_TAGS 2u
#define SYMMETRY_QUOTES "'\""
// the longest number of a term, which an int has room for with CRYSTAL_UNITS over it
#define SYMMETRY_NUMBER_DIGITS 6u

// the names of the column of the operations, the present one and that of older deposits
static const char *const s_tags[SYMMETRY_TAGS] = {"_space_group_symop_operation_xyz", "_symmetry_equiv_pos_as_xyz"};

// one axis of an operation, as the sum of its terms
typedef struct
{
    int turns[EXACT_PERIOD_AXES];
    int shift;
    unsigned int terms;
} SymmetryRow;

static unsigned int symmetry_digits(const CrystalText *text, unsigned int at)
{
    // Explicit cast of a run inside a line
    return (at >= text->length) ? 0u
                                : (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text->text[at],
                                                           .cap = text->length - at, .other = SYMMETRY_DIGITS,
                                                           .other_cap = EMBED_SIZEOF(SYMMETRY_DIGITS));
}

static unsigned int symmetry_spaces(const CrystalText *text, unsigned int at)
{
    // Explicit cast of a run inside a line
    return (at >= text->length) ? 0u
                                : (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &text->text[at],
                                                           .cap = text->length - at, .other = " ", .other_cap = 2u);
}

static int symmetry_number(const CrystalText *text, unsigned int at, unsigned int digits)
{
    int number = 0;
    for (unsigned int digit = 0u; digit < digits; digit += 1u)
    {
        number = (number * 10) + (text->text[at + digit] - '0');
    }
    return number;
}

// A decimal of `digits` bytes at `at`, which must be a whole count of units
static CrystalOperationAnswer symmetry_decimal(const CrystalText *text, unsigned int at, unsigned int digits,
                                               int *units)
{
    ExactDecimal value;
    long long scaled = 0LL;
    if ((exact_decimal_read(&text->text[at], digits, &value) != EXACT_DECIMAL_READ) ||
        !exact_decimal_times(value.units, CRYSTAL_UNITS, &scaled) ||
        ((scaled % exact_decimal_ten(value.places)) != 0LL))
    {
        return CRYSTAL_OPERATION_PART;
    }
    // Explicit cast of a translation of a few cells
    *units = (int)(scaled / exact_decimal_ten(value.places));
    return CRYSTAL_OPERATION_READ;
}

// The number at `at`: a part such as 2/3, a decimal, or a whole count of cells. `*next` is the place after it
static CrystalOperationAnswer symmetry_shift(const CrystalText *text, unsigned int at, unsigned int *next, int *units)
{
    const unsigned int whole = symmetry_digits(text, at);
    unsigned int bar = at + whole;
    bar += symmetry_spaces(text, bar);
    const int is_part = (whole != 0u) && (bar < text->length) && (text->text[bar] == '/');
    const unsigned int below = is_part ? (bar + 1u + symmetry_spaces(text, bar + 1u)) : 0u;
    const unsigned int below_digits = is_part ? symmetry_digits(text, below) : 0u;
    const int is_decimal = ((at + whole) < text->length) && (text->text[at + whole] == '.');
    const unsigned int places = is_decimal ? symmetry_digits(text, at + whole + 1u) : 0u;
    if ((whole > SYMMETRY_NUMBER_DIGITS) || (below_digits > SYMMETRY_NUMBER_DIGITS))
    {
        return CRYSTAL_OPERATION_PART;
    }
    if (below_digits != 0u)
    {
        const int part = symmetry_number(text, below, below_digits);
        *next = below + below_digits;
        if (part == 0)
        {
            return CRYSTAL_OPERATION_OTHER;
        }
        *units = ((CRYSTAL_UNITS % part) == 0) ? (symmetry_number(text, at, whole) * (CRYSTAL_UNITS / part)) : 0;
        return ((CRYSTAL_UNITS % part) == 0) ? CRYSTAL_OPERATION_READ : CRYSTAL_OPERATION_PART;
    }
    if (places != 0u)
    {
        *next = at + whole + 1u + places;
        return symmetry_decimal(text, at, whole + 1u + places, units);
    }
    *next = at + whole;
    *units = symmetry_number(text, at, whole) * CRYSTAL_UNITS;
    return CRYSTAL_OPERATION_READ;
}

// The terms of one axis. A byte that starts no term does not count
static CrystalOperationAnswer symmetry_row(const CrystalText *text, SymmetryRow *row)
{
    unsigned int at = 0u;
    *row = (SymmetryRow){0};
    while (at < text->length)
    {
        const char sign = text->text[at];
        const unsigned int signed_at = ((sign == '+') || (sign == '-')) ? (at + 1u) : at;
        const unsigned int start = signed_at + symmetry_spaces(text, signed_at);
        const int way = (sign == '-') ? -1 : 1;
        // Explicit casts: a letter in its lower case, and 0 past the end
        const char letter = (start < text->length)
                                ? (char)EMBED_CALL(ascii.lower, AsciiCfg, .byte = (embed_u8)text->text[start])
                                : '\0';
        const int is_number =
            (symmetry_digits(text, start) != 0u) || ((letter == '.') && (symmetry_digits(text, start + 1u) != 0u));
        if ((letter == 'x') || (letter == 'y') || (letter == 'z'))
        {
            row->turns[letter - 'x'] += way;
            row->terms += 1u;
            at = start + 1u;
        }
        else if (is_number)
        {
            int units = 0;
            const CrystalOperationAnswer answer = symmetry_shift(text, start, &at, &units);
            if (answer != CRYSTAL_OPERATION_READ)
            {
                return answer;
            }
            row->shift += way * units;
            row->terms += 1u;
        }
        else
        {
            at += 1u;
        }
    }
    return (row->terms != 0u) ? CRYSTAL_OPERATION_READ : CRYSTAL_OPERATION_OTHER;
}

CrystalOperationAnswer crystal_operation_read(const char *text, unsigned int length, CrystalOperation *operation)
{
    unsigned int at = 0u;
    CrystalOperationAnswer answer = CRYSTAL_OPERATION_READ;
    CrystalText rows[EXACT_PERIOD_AXES];
    for (unsigned int axis = 0u; axis < EXACT_PERIOD_AXES; axis += 1u)
    {
        // Explicit cast of a run inside a line
        const unsigned int run = (at < length)
                                     ? (unsigned int)EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at],
                                                                .cap = length - at, .other = ",", .other_cap = 2u)
                                     : 0u;
        const int last = axis == (EXACT_PERIOD_AXES - 1u);
        // the first two parts end on a comma, and the third on the end of the text
        if ((at > length) || (last != ((at + run) >= length)))
        {
            return CRYSTAL_OPERATION_OTHER;
        }
        rows[axis] = (CrystalText){.text = &text[at], .length = run};
        at += run + 1u;
    }
    for (unsigned int axis = 0u; (axis < EXACT_PERIOD_AXES) && (answer == CRYSTAL_OPERATION_READ); axis += 1u)
    {
        SymmetryRow row;
        answer = symmetry_row(&rows[axis], &row);
        for (unsigned int from = 0u; from < EXACT_PERIOD_AXES; from += 1u)
        {
            operation->turns[axis][from] = row.turns[from];
        }
        operation->shift[axis] = row.shift;
    }
    return answer;
}

static int symmetry_same(const CrystalOperation *one, const CrystalOperation *other)
{
    int same = 1;
    for (unsigned int axis = 0u; axis < EXACT_PERIOD_AXES; axis += 1u)
    {
        same = same && (one->shift[axis] == other->shift[axis]);
        for (unsigned int from = 0u; from < EXACT_PERIOD_AXES; from += 1u)
        {
            same = same && (one->turns[axis][from] == other->turns[axis][from]);
        }
    }
    return same;
}

// a line with no quote at its ends, and no number of a row before the operation
static CrystalText symmetry_bare(const CrystalText *line)
{
    CrystalText bare = *line;
    // Explicit casts of runs inside a line
    const unsigned int before =
        (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = bare.text, .cap = bare.length,
                                 .other = SYMMETRY_QUOTES, .other_cap = EMBED_SIZEOF(SYMMETRY_QUOTES));
    bare.text = &bare.text[before];
    bare.length -= before;
    bare.length -= (bare.length == 0u) ? 0u
                                       : (unsigned int)EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = bare.text,
                                                                  .cap = bare.length, .other = SYMMETRY_QUOTES,
                                                                  .other_cap = EMBED_SIZEOF(SYMMETRY_QUOTES));
    const unsigned int digits = symmetry_digits(&bare, 0u);
    const unsigned int spaces = (digits != 0u) ? symmetry_spaces(&bare, digits) : 0u;
    if (spaces != 0u)
    {
        bare.text = &bare.text[digits + spaces];
        bare.length -= digits + spaces;
    }
    return bare;
}

// The place in the text after the first line that ends on the tag, or 0 where no line does
static unsigned long long symmetry_block(const CrystalDeposit *deposit, const char *tag)
{
    unsigned long long at = 0ULL;
    CrystalText line;
    while (crystal_line(deposit->text, deposit->size, &at, &line))
    {
        if (crystal_same(&line, tag))
        {
            return at;
        }
    }
    return 0ULL;
}

unsigned int crystal_operations(const CrystalDeposit *deposit, CrystalOperation operations[CRYSTAL_OPERATIONS])
{
    unsigned int count = 0u;
    for (unsigned int tag = 0u; (tag < SYMMETRY_TAGS) && (count == 0u); tag += 1u)
    {
        unsigned long long at = symmetry_block(deposit, s_tags[tag]);
        CrystalText line;
        int first = 1;
        // the name of another column can come after that of the operations, and the first line thus never ends them
        while ((at != 0ULL) && crystal_line(deposit->text, deposit->size, &at, &line) &&
               (first || (!crystal_starts(&line, "_") && !crystal_starts(&line, "loop_"))))
        {
            first = first && (line.length == 0u);
            const CrystalText bare = symmetry_bare(&line);
            CrystalOperation operation;
            const CrystalOperationAnswer answer = (crystal_starts(&bare, "#") || crystal_starts(&bare, "data_") ||
                                                   crystal_starts(&bare, "_") || crystal_starts(&bare, "loop_"))
                                                      ? CRYSTAL_OPERATION_OTHER
                                                      : crystal_operation_read(bare.text, bare.length, &operation);
            int is_new = answer == CRYSTAL_OPERATION_READ;
            for (unsigned int before = 0u; (before < count) && is_new; before += 1u)
            {
                is_new = !symmetry_same(&operations[before], &operation);
            }
            if ((answer == CRYSTAL_OPERATION_PART) || (is_new && (count == CRYSTAL_OPERATIONS)))
            {
                return 0u;
            }
            if (is_new)
            {
                operations[count] = operation;
                count += 1u;
            }
        }
    }
    if (count == 0u)
    {
        operations[0] = (CrystalOperation){.turns = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
        count = 1u;
    }
    return count;
}

int crystal_expanded(const CrystalSites *sites, const CrystalOperation *operations, unsigned int count,
                     ExactPoint *moved)
{
    if (sites->scale > CRYSTAL_SYMMETRY_PLACES)
    {
        return 0;
    }
    const long long unit = exact_decimal_ten(sites->scale);
    const long long cell = CRYSTAL_UNITS * unit;
    for (unsigned int at = 0u; at < sites->count; at += 1u)
    {
        const ExactPoint *const site = &sites->points[at];
        long long along[EXACT_PERIOD_AXES];
        for (unsigned int axis = 0u; axis < EXACT_PERIOD_AXES; axis += 1u)
        {
            // The remainder over one cell. A turn is a whole number, and the moved remainder is thus the same
            along[axis] = (site->along[axis] % unit) * CRYSTAL_UNITS;
        }
        for (unsigned int each = 0u; each < count; each += 1u)
        {
            const CrystalOperation *const operation = &operations[each];
            ExactPoint *const point = &moved[((unsigned long long)at * count) + each];
            point->value = site->value;
            for (unsigned int axis = 0u; axis < EXACT_PERIOD_AXES; axis += 1u)
            {
                const long long sum = (operation->turns[axis][0] * along[0]) + (operation->turns[axis][1] * along[1]) +
                                      (operation->turns[axis][2] * along[2]) +
                                      ((operation->shift[axis] % CRYSTAL_UNITS) * unit);
                const long long rest = sum % cell;
                point->along[axis] = (rest < 0LL) ? (rest + cell) : rest;
            }
        }
    }
    return 1;
}
