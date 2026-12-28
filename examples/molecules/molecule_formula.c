// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// molecule_formula.c: the outer shell, the three conditions, and the symbols of a formula
#include "molecule_formula.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"

#define FORMULA_DIGITS "0123456789"
#define FORMULA_SIGNS "+-"
// the header of the last column of the wide set
#define FORMULA_HEADER "MolecularFormula"
#define FORMULA_FIRST_CLOSURE 2u
#define FORMULA_CLOSURE 8u
// the most digits of a count that this reads
#define FORMULA_COUNT_DIGITS 6u

FormulaShell formula_shell(unsigned int number)
{
    ElementElectron electrons[ELEMENT_COUNT];
    const unsigned int count = element_electrons(number, electrons);
    int outer = 0;
    unsigned int valence = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        outer = (electrons[at].principal > outer) ? electrons[at].principal : outer;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the outer shell closes on its s and its p electrons
        valence += ((electrons[at].principal == outer) && (electrons[at].azimuthal <= 1)) ? 1u : 0u;
    }
    return (FormulaShell){.valence = valence, .closure = (outer == 1) ? FORMULA_FIRST_CLOSURE : FORMULA_CLOSURE};
}

unsigned int formula_bonds(const FormulaShell *shell)
{
    const unsigned int short_of = shell->closure - shell->valence;
    return (shell->valence < short_of) ? shell->valence : short_of;
}

void formula_added(FormulaSum *sum, unsigned int atoms, unsigned int bonds)
{
    sum->atoms += atoms;
    sum->bonds += atoms * bonds;
    sum->most = ((atoms != 0u) && (bonds > sum->most)) ? bonds : sum->most;
}

FormulaAnswer formula_joined(const FormulaSum *sum)
{
    if (sum->atoms <= 1u)
    {
        // one atom alone is a molecule only where it makes no bond
        return (sum->atoms == 0u) ? FORMULA_NO_ATOMS : ((sum->bonds == 0u) ? FORMULA_LEGAL : FORMULA_SINGLE);
    }
    if ((sum->bonds % 2u) != 0u)
    {
        return FORMULA_ODD;
    }
    if ((2u * sum->most) > sum->bonds)
    {
        return FORMULA_OVER;
    }
    return (sum->bonds < (2u * (sum->atoms - 1u))) ? FORMULA_FEW : FORMULA_LEGAL;
}

static unsigned int formula_digits(const char *text, unsigned long long length)
{
    // Explicit casts of a run inside a line
    return (length == 0ULL)
               ? 0u
               : (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text, .cap = (embed_word)length,
                                          .other = FORMULA_DIGITS, .other_cap = EMBED_SIZEOF(FORMULA_DIGITS));
}

// the length of a formula without the charge at its end: a sign and the digits after it
static unsigned long long formula_neutral(const char *text, unsigned long long length)
{
    const unsigned long long digits =
        (length == 0ULL) ? 0ULL
                         : EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = text, .cap = (embed_word)length,
                                      .other = FORMULA_DIGITS, .other_cap = EMBED_SIZEOF(FORMULA_DIGITS));
    const unsigned long long before = length - digits;
    const int charge = (before != 0ULL) && ((text[before - 1ULL] == '+') || (text[before - 1ULL] == '-'));
    return charge ? (before - 1ULL) : length;
}

void formula_read(const char *text, unsigned long long length, Formula *formula)
{
    *formula = (Formula){0};
    formula->charged =
        (length != 0ULL) && (EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = text, .cap = (embed_word)length,
                                        .other = FORMULA_SIGNS, .other_cap = EMBED_SIZEOF(FORMULA_SIGNS)) < length);
    const unsigned long long end = formula_neutral(text, length);
    unsigned long long at = 0ULL;
    while (at < end)
    {
        char symbol[ELEMENT_SYMBOL] = {text[at], '\0'};
        // Explicit casts of one byte of the text
        if (!EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_UPPER, .byte = (embed_u8)text[at]))
        {
            at += 1ULL;
            continue;
        }
        at += 1ULL;
        if ((at < end) && EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_LOWER, .byte = (embed_u8)text[at]))
        {
            symbol[1] = text[at];
            at += 1ULL;
        }
        const unsigned int digits = formula_digits(&text[at], end - at);
        const unsigned int number = element_number(symbol);
        unsigned int count = (digits == 0u) ? 1u : 0u;
        for (unsigned int digit = 0u; (digit < digits) && (digit < FORMULA_COUNT_DIGITS); digit += 1u)
        {
            // Explicit cast of a digit
            count = (count * 10u) + (unsigned int)(text[at + digit] - '0');
        }
        at += digits;
        formula->other = formula->other || (number == 0u) || (digits > FORMULA_COUNT_DIGITS);
        formula->counts[number] += count;
    }
}

int formula_next(const char *text, unsigned long long size, unsigned long long *at, const char **field,
                 unsigned long long *length)
{
    while (*at < size)
    {
        const char *const line = &text[*at];
        // Explicit casts of a run inside the file
        const embed_word run = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line,
                                          .cap = (embed_word)(size - *at), .other = "\r\n", .other_cap = 3u);
        const char *const comma =
            (run == 0u) ? EMBED_NULL
                        : EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = line, .cap = run, .byte = ',');
        const char *start = (comma != EMBED_NULL) ? (comma + 1) : line;
        embed_word left = run - (embed_word)(start - line);
        const embed_word before = (left == 0u) ? 0u
                                               : EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = start, .cap = left,
                                                            .other = " \t\"", .other_cap = 4u);
        start += before;
        left -= before;
        left -= (left == 0u) ? 0u
                             : EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = start, .cap = left,
                                          .other = " \t\"", .other_cap = 4u);
        *at += (unsigned long long)run + 1ULL;
        const embed_word header = EMBED_SIZEOF(FORMULA_HEADER) - 1u;
        const int is_header = (left == header) && (EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = start, .cap = header,
                                                              .other = FORMULA_HEADER, .other_cap = header) >= header);
        if ((left != 0u) && !is_header)
        {
            *field = start;
            *length = left;
            return 1;
        }
    }
    return 0;
}

void formula_tallied(FormulaTally *tally, FormulaAnswer answer)
{
    if (tally->counts[answer] == 0u)
    {
        tally->order[tally->found] = answer;
        tally->found += 1u;
    }
    tally->counts[answer] += 1u;
}

void formula_tally_put(VerbaLinea *line, const FormulaTally *tally, const char *label,
                       const char *const words[FORMULA_ANSWERS], unsigned int columns)
{
    int put[FORMULA_ANSWERS] = {0};
    for (unsigned int row = 0u; row < tally->found; row += 1u)
    {
        unsigned int next = FORMULA_ANSWERS;
        for (unsigned int at = 0u; at < tally->found; at += 1u)
        {
            next = (!put[at] && ((next == FORMULA_ANSWERS) ||
                                 (tally->counts[tally->order[at]] > tally->counts[tally->order[next]])))
                       ? at
                       : next;
        }
        put[next] = 1;
        mmgr_line_put(line, label);
        mmgr_line_put_columns(line, words[tally->order[next]], columns);
        mmgr_line_ch(line, ' ');
        mmgr_line_decimal(line, tally->counts[tally->order[next]], 1u);
        mmgr_line_ch(line, '\n');
    }
}

void formula_number_put(VerbaLinea *line, unsigned int number, unsigned int columns)
{
    char cell[16];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_decimal(&words, number, 1u);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}
