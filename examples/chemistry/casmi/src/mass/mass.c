// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file mass.c
 * @brief Exact masses over NIST's isotope table, and a measured m/z set against them exactly.
 */
#include "mass.h"
#include "../../../../../includes/platform/platform.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"

#include "isotope_table.h"

/** Symbol indices: an upper-case character, then nothing or one lower-case character. */
#define MASS_SYMBOL_INDEX_COUNT (26u * 27u)

/** Not yet looked up, in the monoisotope memo. */
#define MASS_MEMO_UNSET (-2LL)

/** A sum past this is refused, maintaining every mass and product in range. */
#define MASS_LIMIT (1LL << 62)

static long long s_monoisotope_memo[MASS_SYMBOL_INDEX_COUNT];
static int s_memo_ready = 0;

const CasmiIsotope *casmi_isotope_table(unsigned int *count)
{
    *count = CASMI_ISOTOPE_COUNT;
    return casmi_isotope;
}

static long long mass_symbol_index(const char *symbol, unsigned long long length)
{
    if (length == 0ULL || length > 2ULL || symbol[0] < 'A' || symbol[0] > 'Z')
    {
        return ENGINE_BYTES_ERROR;
    }
    const long long upper = (long long)(symbol[0] - 'A');
    if (length == 1ULL)
    {
        return upper * 27LL;
    }
    if (symbol[1] < 'a' || symbol[1] > 'z')
    {
        return ENGINE_BYTES_ERROR;
    }
    return (upper * 27LL) + 1LL + (long long)(symbol[1] - 'a');
}

static long long mass_monoisotope_search(const char *symbol, unsigned long long length)
{
    long long chosen = ENGINE_BYTES_ERROR;
    long long chosen_composition = -1LL;
    unsigned int listed = 0u;
    for (unsigned int isotope = 0u; isotope < CASMI_ISOTOPE_COUNT; isotope += 1u)
    {
        const CasmiIsotope *const entry = &casmi_isotope[isotope];
        if ((EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = entry->symbol, .cap = PLATFORM_TEXT_TO_TERMINATOR) !=
             length) ||
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = entry->symbol, .other = symbol, .bytes = (embed_word)length) !=
             0))
        {
            continue;
        }
        listed += 1u;
        if (entry->composition > chosen_composition)
        {
            chosen = (long long)isotope;
            chosen_composition = entry->composition;
        }
        else if ((chosen_composition < 0LL) && (chosen < 0LL))
        {
            chosen = (long long)isotope;
        }
    }
    // With no abundance anywhere, only a lone isotope names itself; several would be a guess.
    if ((chosen_composition < 0LL) && (listed != 1u))
    {
        return ENGINE_BYTES_ERROR;
    }
    return chosen;
}

long long casmi_isotope_monoisotope(const char *symbol, unsigned long long length)
{
    const long long symbol_index = mass_symbol_index(symbol, length);
    if (symbol_index < 0LL)
    {
        return ENGINE_BYTES_ERROR;
    }
    if (!s_memo_ready)
    {
        for (unsigned int each = 0u; each < MASS_SYMBOL_INDEX_COUNT; each += 1u)
        {
            s_monoisotope_memo[each] = MASS_MEMO_UNSET;
        }
        s_memo_ready = 1;
    }
    if (s_monoisotope_memo[symbol_index] == MASS_MEMO_UNSET)
    {
        s_monoisotope_memo[symbol_index] = mass_monoisotope_search(symbol, length);
    }
    return s_monoisotope_memo[symbol_index];
}

/** Reads one run of decimal digits; an absent run is 1. Refuses past 2^31. */
static int mass_count_read(const char *text, unsigned long long length, unsigned long long *at, long long *count)
{
    long long value = 0LL;
    int seen = 0;
    // Explicit cast reads the byte of the text as its code point
    while ((*at < length) && EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = (embed_u8)text[*at]))
    {
        value = (value * 10LL) + (long long)(text[*at] - '0');
        if (value > (1LL << 31))
        {
            return 0;
        }
        seen = 1;
        *at += 1ULL;
    }
    *count = seen ? value : 1LL;
    return 1;
}

/** Adds sign x the formula text[start, end) into formula, merging a repeated element. */
static int mass_formula_add(const char *text, unsigned long long start, unsigned long long end, long long sign,
                            CasmiFormula *formula)
{
    unsigned long long at = start;
    if (at == end)
    {
        return 0;
    }
    while (at < end)
    {
        // Explicit cast reads the byte of the text as its code point
        if (!EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_UPPER, .byte = (embed_u8)text[at]))
        {
            return 0;
        }
        const unsigned long long symbol_start = at;
        at += 1ULL;
        // Explicit cast reads the byte of the text as its code point
        if ((at < end) && EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_LOWER, .byte = (embed_u8)text[at]))
        {
            at += 1ULL;
        }
        const long long isotope = casmi_isotope_monoisotope(text + symbol_start, at - symbol_start);
        long long count = 0LL;
        if ((isotope < 0LL) || !mass_count_read(text, end, &at, &count))
        {
            return 0;
        }
        unsigned int symbol_index = 0u;
        while ((symbol_index < formula->element_count) && (formula->isotope[symbol_index] != (unsigned int)isotope))
        {
            symbol_index += 1u;
        }
        if (symbol_index == formula->element_count)
        {
            if (symbol_index >= CASMI_FORMULA_ELEMENTS_MAX)
            {
                return 0;
            }
            // isotope is an index below CASMI_ISOTOPE_COUNT; it fits unsigned int.
            formula->isotope[symbol_index] = (unsigned int)isotope;
            formula->count[symbol_index] = 0LL;
            formula->element_count += 1u;
        }
        formula->count[symbol_index] += sign * count;
    }
    return 1;
}

long long casmi_formula_read(const CasmiFormulaRead *args)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->formula, .bytes = EMBED_SIZEOF(*args->formula), .val = 0);
    if (!mass_formula_add(args->text, 0ULL, args->length, 1LL, args->formula))
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = args->formula, .bytes = EMBED_SIZEOF(*args->formula), .val = 0);
        return ENGINE_BYTES_ERROR;
    }
    return (long long)args->formula->element_count;
}

long long casmi_formula_mass(const CasmiFormula *formula)
{
    long long total = 0LL;
    for (unsigned int symbol_index = 0u; symbol_index < formula->element_count; symbol_index += 1u)
    {
        const long long each = casmi_isotope[formula->isotope[symbol_index]].mass;
        const long long count = formula->count[symbol_index];
        const long long magnitude = (count < 0LL) ? -count : count;
        if ((magnitude != 0LL) && (each > MASS_LIMIT / magnitude))
        {
            return ENGINE_BYTES_ERROR;
        }
        total += count * each;
        if ((total > MASS_LIMIT) || (total < -MASS_LIMIT))
        {
            return ENGINE_BYTES_ERROR;
        }
    }
    return total;
}

long long casmi_adduct_read(const CasmiAdductRead *args)
{
    const char *const text = args->text;
    const unsigned long long length = args->length;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->adduct, .bytes = EMBED_SIZEOF(*args->adduct), .val = 0);
    unsigned long long at = 0ULL;
    if ((length < 4ULL) || (text[0] != '['))
    {
        return ENGINE_BYTES_ERROR;
    }
    at = 1ULL;
    long long molecules = 0LL;
    if (!mass_count_read(text, length, &at, &molecules) || (at >= length) || (text[at] != 'M'))
    {
        return ENGINE_BYTES_ERROR;
    }
    at += 1ULL;
    CasmiFormula added;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &added, .bytes = EMBED_SIZEOF(added), .val = 0);
    while ((at < length) && (text[at] != ']'))
    {
        long long sign = 0LL;
        if (text[at] == '+')
        {
            sign = 1LL;
        }
        else if (text[at] == '-')
        {
            sign = -1LL;
        }
        else
        {
            return ENGINE_BYTES_ERROR;
        }
        at += 1ULL;
        long long times = 0LL;
        if (!mass_count_read(text, length, &at, &times))
        {
            return ENGINE_BYTES_ERROR;
        }
        const unsigned long long term_start = at;
        // Explicit cast takes the bytes left of the text as a count in memory, which an embed_word counts
        at += EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at], .cap = (embed_word)(length - at),
                         .other = "+-]");
        if (!mass_formula_add(text, term_start, at, sign * times, &added))
        {
            return ENGINE_BYTES_ERROR;
        }
    }
    if (at >= length)
    {
        return ENGINE_BYTES_ERROR;
    }
    at += 1ULL;
    long long charge = 0LL;
    if (!mass_count_read(text, length, &at, &charge) || (at + 1ULL != length))
    {
        return ENGINE_BYTES_ERROR;
    }
    if (text[at] == '-')
    {
        charge = -charge;
    }
    else if (text[at] != '+')
    {
        return ENGINE_BYTES_ERROR;
    }
    const long long added_mass = casmi_formula_mass(&added);
    if (added_mass == ENGINE_BYTES_ERROR)
    {
        return ENGINE_BYTES_ERROR;
    }
    args->adduct->molecules = molecules;
    args->adduct->added = added_mass;
    args->adduct->charge = charge;
    args->adduct->terms = added;
    return 0LL;
}

long long casmi_ion_numerator(long long neutral_mass, const CasmiAdduct *adduct)
{
    if ((adduct->molecules <= 0LL) || (adduct->charge == 0LL) || (neutral_mass <= 0LL) ||
        (neutral_mass > MASS_LIMIT / adduct->molecules))
    {
        return ENGINE_BYTES_ERROR;
    }
    const long long numerator =
        (adduct->molecules * neutral_mass) + adduct->added - (adduct->charge * CASMI_ELECTRON_MASS);
    if ((numerator <= 0LL) || (numerator > MASS_LIMIT))
    {
        return ENGINE_BYTES_ERROR;
    }
    return numerator;
}
