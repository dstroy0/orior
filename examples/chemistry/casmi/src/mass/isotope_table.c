// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file isotope_table.c
 * @brief Writes isotope_table.h beside it from NIST's table of every isotope.
 *
 * Usage: isotope_table NIST_TEXT OUTPUT_HEADER
 *
 * NIST_TEXT is the "all elements, all isotopes" plain-text output of NIST's Atomic Weights and
 * Isotopic Compositions (physics.nist.gov/cgi-bin/Compositions/are_alone.pl, ascii2, isotype=all).
 * Every isotope NIST lists is written, with no element left out. A relative atomic mass enters as
 * an exact integer count of femtodaltons, 10^-15 Da. Its parenthesized uncertainty enters in the
 * same unit, and a '#' after it, NIST's mark for an estimated value, is retained as a flag. An isotopic
 * composition enters as an exact count of 10^-10 parts with its parenthesized uncertainty at the same
 * unit, or -1 for both where NIST gives none. A standard atomic weight written as an interval
 * [low,high], IUPAC's range over normal terrestrial materials, enters as its two ends in femtodaltons;
 * any other form leaves both -1. A value written past those places is refused and the table is not
 * written: nothing is rounded.
 */
#include "../../../../../includes/base/error_frame/error_note.h"
#include "../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

/** Decimal places a mass is stored at: femtodaltons. */
#define TABLE_MASS_PLACES 15u

/** Decimal places a composition is stored at. */
#define TABLE_COMPOSITION_PLACES 10u

/** Longest line of NIST's text this reads. */
#define TABLE_LINE_BYTES 512u

/** Max isotopes the table contains; NIST lists about 3,400. */
#define TABLE_ISOTOPES_MAX 8192u

typedef struct
{
    unsigned int atomic_number;
    char symbol[8];
    unsigned int mass_number;
    long long mass;
    long long mass_uncertainty;
    int mass_estimated;
    long long composition;
    long long composition_uncertainty;
    long long weight_low;
    long long weight_high;
} TableIsotope;

static TableIsotope s_isotope[TABLE_ISOTOPES_MAX];

/**
 * Reads a decimal "digits.digits(uncertainty)" or "digits.digits" as an exact integer at places.
 *
 * @return 1 where it was read exactly, 0 where the text is malformed or contains more places
 */
static int table_decimal_read(const char *text, unsigned int places, long long *value, long long *uncertainty,
                              int *estimated)
{
    long long whole = 0LL;
    unsigned int fraction_places = 0u;
    int seen_point = 0;
    int seen_digit = 0;
    const char *at = text;
    for (; (*at >= '0' && *at <= '9') || *at == '.'; at += 1)
    {
        if (*at == '.')
        {
            if (seen_point)
            {
                return 0;
            }
            seen_point = 1;
            continue;
        }
        if (seen_point)
        {
            fraction_places += 1u;
        }
        if (whole > (9000000000000000000LL - 9LL) / 10LL)
        {
            return 0;
        }
        whole = (whole * 10LL) + (long long)(*at - '0');
        seen_digit = 1;
    }
    if (!seen_digit || fraction_places > places)
    {
        return 0;
    }
    long long unit_scale = 1LL;
    for (unsigned int place = fraction_places; place < places; place += 1u)
    {
        if (whole > 900000000000000000LL)
        {
            return 0;
        }
        whole *= 10LL;
        unit_scale *= 10LL;
    }
    *value = whole;
    long long spread = 0LL;
    int flagged = 0;
    if (*at == '(')
    {
        at += 1;
        for (; *at >= '0' && *at <= '9'; at += 1)
        {
            spread = (spread * 10LL) + (long long)(*at - '0');
        }
        if (*at == '#')
        {
            flagged = 1;
            at += 1;
        }
        if (*at != ')')
        {
            return 0;
        }
        at += 1;
    }
    if (*at == '#')
    {
        flagged = 1;
        at += 1;
    }
    at += EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \r\n\t");
    if (*at != '\0')
    {
        return 0;
    }
    // The uncertainty counts units of the last written place, which is unit_scale units at places.
    if (uncertainty != EMBED_NULL)
    {
        *uncertainty = spread * unit_scale;
    }
    if (estimated != EMBED_NULL)
    {
        *estimated = flagged;
    }
    return 1;
}

/**
 * Reads a standard atomic weight "[low,high]" as its two ends at femtodaltons. A single bracketed
 * mass number such as "[227]", or a "value(uncertainty)", is not an interval and leaves both -1.
 *
 * @return 1 where the text was read, as an interval or as no interval; 0 where an interval's end is
 *         malformed or contains more places
 */
static int table_interval_read(const char *text, long long *low, long long *high)
{
    *low = -1LL;
    *high = -1LL;
    if (*text != '[')
    {
        return 1;
    }
    const char *const comma =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ',');
    const char *const close =
        EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = ']');
    if (comma == EMBED_NULL || close == EMBED_NULL || close < comma)
    {
        return 1;
    }
    char end[64];
    const embed_word low_length = (embed_word)(comma - (text + 1));
    const embed_word high_length = (embed_word)(close - (comma + 1));
    if (low_length == 0u || low_length >= EMBED_SIZEOF(end) || high_length == 0u || high_length >= EMBED_SIZEOF(end))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = end, .src = text + 1, .bytes = low_length);
    end[low_length] = '\0';
    if (!table_decimal_read(end, TABLE_MASS_PLACES, low, EMBED_NULL, EMBED_NULL))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = end, .src = comma + 1, .bytes = high_length);
    end[high_length] = '\0';
    return table_decimal_read(end, TABLE_MASS_PLACES, high, EMBED_NULL, EMBED_NULL);
}

static const char *table_field(const char *line, const char *name)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (!EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = line, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = name,
                    .ci = EMBED_FALSE))
    {
        return EMBED_NULL;
    }
    return line + length;
}

int program_main(int argument_count, char **arguments)
{
    if (argument_count != 3)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "usage: ");
            mmgr_line_put(&engine_note.line, arguments[0]);
            mmgr_line_put(&engine_note.line, " NIST_TEXT OUTPUT_HEADER");
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 2;
    }
    PlatformFile *const input = platform_file_open(arguments[1], "rb");
    if (input == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "cannot open ");
            mmgr_line_put(&engine_note.line, arguments[1]);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    char line[TABLE_LINE_BYTES];
    unsigned int count = 0u;
    unsigned int line_number = 0u;
    TableIsotope current;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &current, .bytes = EMBED_SIZEOF(current), .val = 0);
    int refused = 0;
    while (!refused && (platform_file_text_read(line, (int)EMBED_SIZEOF(line), input) != EMBED_NULL))
    {
        line_number += 1u;
        const char *value = EMBED_NULL;
        if ((value = table_field(line, "Atomic Number = ")) != EMBED_NULL)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &current, .bytes = EMBED_SIZEOF(current), .val = 0);
            current.atomic_number = (unsigned int)(unsigned long)EMBED_CALL(
                cellul.to_ulong_in, TransfiguroCfg, .src = value, .end = EMBED_NULL, .base = 10);
            current.composition = -1LL;
            current.composition_uncertainty = -1LL;
            current.weight_low = -1LL;
            current.weight_high = -1LL;
        }
        else if ((value = table_field(line, "Atomic Symbol = ")) != EMBED_NULL)
        {
            embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = value,
                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \r\n");
            if (length == 0u || length >= EMBED_SIZEOF(current.symbol))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "line ");
                    mmgr_line_decimal(&engine_note.line, line_number, 1u);
                    mmgr_line_put(&engine_note.line, ": symbol refused");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                refused = 1;
                continue;
            }
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = current.symbol, .src = value, .bytes = length);
            current.symbol[length] = '\0';
        }
        else if ((value = table_field(line, "Mass Number = ")) != EMBED_NULL)
        {
            current.mass_number = (unsigned int)(unsigned long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                          .src = value, .end = EMBED_NULL, .base = 10);
        }
        else if ((value = table_field(line, "Relative Atomic Mass = ")) != EMBED_NULL)
        {
            if (!table_decimal_read(value, TABLE_MASS_PLACES, &current.mass, &current.mass_uncertainty,
                                    &current.mass_estimated))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "line ");
                    mmgr_line_decimal(&engine_note.line, line_number, 1u);
                    mmgr_line_put(&engine_note.line, ": mass refused: ");
                    mmgr_line_put(&engine_note.line, line);
                    engine_note_written(&engine_note);
                }
                refused = 1;
                continue;
            }
        }
        else if ((value = table_field(line, "Isotopic Composition = ")) != EMBED_NULL)
        {
            const char *const start = value + EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = value,
                                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " ");
            if ((*start != '\r' && *start != '\n' && *start != '\0') &&
                !table_decimal_read(start, TABLE_COMPOSITION_PLACES, &current.composition,
                                    &current.composition_uncertainty, EMBED_NULL))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "line ");
                    mmgr_line_decimal(&engine_note.line, line_number, 1u);
                    mmgr_line_put(&engine_note.line, ": composition refused: ");
                    mmgr_line_put(&engine_note.line, line);
                    engine_note_written(&engine_note);
                }
                refused = 1;
                continue;
            }
        }
        else if ((value = table_field(line, "Standard Atomic Weight = ")) != EMBED_NULL)
        {
            if (count >= TABLE_ISOTOPES_MAX || current.symbol[0] == '\0' || current.mass == 0LL)
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "line ");
                    mmgr_line_decimal(&engine_note.line, line_number, 1u);
                    mmgr_line_put(&engine_note.line, ": isotope incomplete or table full");
                    mmgr_line_ch(&engine_note.line, '\n');
                    engine_note_written(&engine_note);
                }
                refused = 1;
                continue;
            }
            if (!table_interval_read(value, &current.weight_low, &current.weight_high))
            {
                {
                    EngineNote engine_note;
                    engine_note_begun(&engine_note);
                    mmgr_line_put(&engine_note.line, "line ");
                    mmgr_line_decimal(&engine_note.line, line_number, 1u);
                    mmgr_line_put(&engine_note.line, ": atomic weight refused: ");
                    mmgr_line_put(&engine_note.line, line);
                    engine_note_written(&engine_note);
                }
                refused = 1;
                continue;
            }
            s_isotope[count] = current;
            count += 1u;
        }
    }
    platform_file_close(input);
    if (refused || count == 0u)
    {
        return 1;
    }
    PlatformFile *const output = platform_file_open(arguments[2], "wb");
    if (output == EMBED_NULL)
    {
        {
            EngineNote engine_note;
            engine_note_begun(&engine_note);
            mmgr_line_put(&engine_note.line, "cannot write ");
            mmgr_line_put(&engine_note.line, arguments[2]);
            mmgr_line_ch(&engine_note.line, '\n');
            engine_note_written(&engine_note);
        }
        return 1;
    }
    {
        mmgr_line_put(platform_file_line(output),
                      "// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR "
                      "LicenseRef-Commercial OR LicenseRef-Educational\n");
    }
    {
        mmgr_line_put(platform_file_line(output), "/**\n * @file isotope_table.h\n * @brief Every isotope NIST lists, "
                                                  "generated by tools/isotope_table.c. Do not edit.\n *\n");
    }
    {
        mmgr_line_put(
            platform_file_line(output),
            " * Source: NIST, Atomic Weights and Isotopic Compositions for All Elements (ascii2, isotype=all),\n");
    }
    {
        mmgr_line_put(
            platform_file_line(output),
            " * data/nist_isotopes.txt. Masses in femtodaltons, 10^-15 Da; compositions and their uncertainties\n");
    }
    {
        mmgr_line_put(platform_file_line(output),
                      " * in 10^-10 parts, -1 where NIST gives none; the standard atomic weight interval's ends in\n");
    }
    {
        mmgr_line_put(platform_file_line(output), " * femtodaltons, -1 where NIST writes no interval. Every value is "
                                                  "the decimal NIST wrote, stored exactly.\n */\n");
    }
    {
        mmgr_line_put(platform_file_line(output), "#ifndef ISOTOPE_TABLE_H\n#define ISOTOPE_TABLE_H\n\n");
    }
    {
        mmgr_line_put(platform_file_line(output), "#define CASMI_ISOTOPE_COUNT ");
        mmgr_line_decimal(platform_file_line(output), count, 1u);
        mmgr_line_put(platform_file_line(output), "u\n\n");
    }
    {
        mmgr_line_put(platform_file_line(output), "static const CasmiIsotope casmi_isotope[CASMI_ISOTOPE_COUNT] = {\n");
    }
    for (unsigned int isotope = 0u; isotope < count; isotope += 1u)
    {
        const TableIsotope *const entry = &s_isotope[isotope];
        {
            mmgr_line_put(platform_file_line(output), "    {");
            mmgr_line_decimal(platform_file_line(output), entry->atomic_number, 1u);
            mmgr_line_put(platform_file_line(output), "u, \"");
            mmgr_line_put(platform_file_line(output), entry->symbol);
            mmgr_line_put(platform_file_line(output), "\", ");
            mmgr_line_decimal(platform_file_line(output), entry->mass_number, 1u);
            mmgr_line_put(platform_file_line(output), "u, ");
            mmgr_line_decimal_signed(platform_file_line(output), entry->mass);
            mmgr_line_put(platform_file_line(output), "ll, ");
            mmgr_line_decimal_signed(platform_file_line(output), entry->mass_uncertainty);
            mmgr_line_put(platform_file_line(output), "ll, ");
            mmgr_line_decimal_signed(platform_file_line(output), entry->mass_estimated);
            mmgr_line_put(platform_file_line(output), ", ");
            mmgr_line_decimal_signed(platform_file_line(output), entry->composition);
            mmgr_line_put(platform_file_line(output), "ll, ");
            mmgr_line_decimal_signed(platform_file_line(output), entry->composition_uncertainty);
            mmgr_line_put(platform_file_line(output), "ll, ");
            mmgr_line_decimal_signed(platform_file_line(output), entry->weight_low);
            mmgr_line_put(platform_file_line(output), "ll, ");
            mmgr_line_decimal_signed(platform_file_line(output), entry->weight_high);
            mmgr_line_put(platform_file_line(output), "ll},\n");
        }
    }
    {
        mmgr_line_put(platform_file_line(output), "};\n\n#endif\n");
    }
    platform_file_close(output);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "wrote ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " isotopes to ");
        mmgr_line_put(output_line, arguments[2]);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}
