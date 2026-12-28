// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PP-6-001
//
// The ideal order of the electrons against the ground states that others published.
//
//   Usage:  examples/particle_physics/build_particle_physics.sh measured_configuration_vs_ideal
//
// The ideal order comes from a rule, and the ground states come from the Atomic Spectra Database of NIST. The script
// utils/maint/data/fetch/fetch_nist_ground_states.py gets the table. Where the two differ, a real atom fills against
// the order. This program reads those atoms off the difference, and it has no list of them.
//
// Most of the elements agree, and that is the control. A comparison where nothing agreed would be a fault of the
// reading. A configuration counts only where its electrons sum to Z. A row that lost an electron is thus an error and
// not an exception.
//
// NIST has a measured neutral atom through element 108. The ten after that have the configurations of a relativistic
// calculation, and the report keeps them apart from the measured ones.
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../element_sequence.h"

#define ORACLE_TABLE "build/nist/ground_states.csv"
// what opens a field of the table, and what closes it
#define ORACLE_OPEN "=\"\""
#define ORACLE_CLOSE "\"\""
#define ORACLE_MARK 3u
// the field of the shells after the number and the name, and the room for one with no terms
#define ORACLE_FIELDS 3u
#define ORACLE_SHELLS 128u
// the shells and the kinds of subshell that a table can name: s, p, d, f and g
#define ORACLE_PRINCIPALS 10u
#define ORACLE_KINDS 5u
#define ORACLE_KIND_LETTERS "spdfg"
#define ORACLE_DIGITS "0123456789"
// the first element with no measured neutral atom, and the last with a measurement
#define ORACLE_PREDICTED 109u

typedef enum
{
    ORACLE_NONE,
    ORACLE_MEASURED,
    ORACLE_CALCULATED
} OracleSource;

// the electrons of each subshell, by its principal number and its kind
typedef struct
{
    unsigned int counts[ORACLE_PRINCIPALS][ORACLE_KINDS];
    OracleSource source;
} OracleState;

// A part of the mapped table
typedef struct
{
    const char *text;
    embed_word length;
} OracleText;

typedef struct
{
    unsigned int agree;
    unsigned int differ;
} OracleTally;

// The calculated ground states from 109 to 118, in the form of a row of NIST.
// Source: Wikipedia, Electron configurations of the elements (data page)
static const char *const s_predicted[ELEMENT_COUNT - ORACLE_PREDICTED + 1u] = {
    "[Rn].5f14.6d7.7s2",      "[Rn].5f14.6d8.7s2",      "[Rn].5f14.6d9.7s2",      "[Rn].5f14.6d10.7s2",
    "[Rn].5f14.6d10.7s2.7p",  "[Rn].5f14.6d10.7s2.7p2", "[Rn].5f14.6d10.7s2.7p3", "[Rn].5f14.6d10.7s2.7p4",
    "[Rn].5f14.6d10.7s2.7p5", "[Rn].5f14.6d10.7s2.7p6"};

// each state is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static unsigned int oracle_electrons(const OracleState *state)
{
    unsigned int sum = 0u;
    for (unsigned int principal = 0u; principal < ORACLE_PRINCIPALS; principal += 1u)
    {
        for (unsigned int kind = 0u; kind < ORACLE_KINDS; kind += 1u)
        {
            sum += state->counts[principal][kind];
        }
    }
    return sum;
}

// `state` with the electrons of the core that a token names in brackets. 1, or 0 where no lighter atom has it
static int oracle_core_added(const char *token, embed_word length, const OracleState *states, OracleState *state)
{
    char symbol[ELEMENT_SYMBOL] = {0};
    if (((length - 2u) >= ELEMENT_SYMBOL) || (token[length - 1u] != ']'))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = symbol, .src = &token[1], .bytes = length - 2u);
    const unsigned int core = element_number(symbol);
    if ((core == 0u) || (states[core].source == ORACLE_NONE))
    {
        return 0;
    }
    for (unsigned int principal = 0u; principal < ORACLE_PRINCIPALS; principal += 1u)
    {
        for (unsigned int kind = 0u; kind < ORACLE_KINDS; kind += 1u)
        {
            state->counts[principal][kind] += states[core].counts[principal][kind];
        }
    }
    return 1;
}

// `state` with the electrons of one subshell: a digit, a letter, and a count that is 1 where it is not there
static int oracle_subshell_added(const char *token, embed_word length, OracleState *state)
{
    const char *const kind = (length >= 2u) ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = ORACLE_KIND_LETTERS,
                                                         .cap = ORACLE_KINDS, .byte = (embed_u8)token[1])
                                            : EMBED_NULL;
    if ((kind == EMBED_NULL) || !EMBED_CALL(cellul.digit, CatenaFinitaCfg, .src = token, .cap = length))
    {
        return 0;
    }
    const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &token[2], .cap = length - 2u,
                                         .other = ORACLE_DIGITS, .other_cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (digits != (length - 2u))
    {
        return 0;
    }
    // Explicit casts of a digit, a place in the letters, and a count of electrons
    state->counts[token[0] - '0'][kind - (const char *)ORACLE_KIND_LETTERS] +=
        (digits != 0u) ? (unsigned int)EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = &token[2], .end = EMBED_NULL)
                       : 1u;
    return 1;
}

// The electrons that a text of shells names, with each core in full from the lighter atoms. A term in parentheses does
// not count. 1, or 0 where a token has another form
static int oracle_occupation(OracleText shells, const OracleState *states, OracleState *state)
{
    char text[ORACLE_SHELLS];
    embed_word length = 0u;
    embed_word at = 0u;
    *state = (OracleState){0};
    if (shells.length >= ORACLE_SHELLS)
    {
        return 0;
    }
    while (at < shells.length)
    {
        const embed_word run = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &shells.text[at],
                                          .cap = shells.length - at, .other = "(", .other_cap = 2u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &text[length], .src = &shells.text[at], .bytes = run);
        length += run;
        at += run;
        const embed_word term = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &shells.text[at],
                                           .cap = shells.length - at, .other = ")", .other_cap = 2u);
        at += term + ((at < shells.length) ? 1u : 0u);
    }
    text[length] = '\0';
    for (at = 0u; at < length;)
    {
        const embed_word run = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = &text[at], .cap = length - at,
                                          .other = ".", .other_cap = 2u);
        const int ok = (run == 0u) || ((text[at] == '[') ? oracle_core_added(&text[at], run, states, state)
                                                         : oracle_subshell_added(&text[at], run, state));
        if (!ok)
        {
            return 0;
        }
        at += run + 1u;
    }
    return 1;
}

// The atomic number and the shells of one row of the table. 1, or 0 where the row has no element
static int oracle_row(OracleText row, unsigned int *number, OracleText *shells)
{
    OracleText fields[ORACLE_FIELDS];
    embed_word at = 0u;
    for (unsigned int field = 0u; field < ORACLE_FIELDS; field += 1u)
    {
        const char *const open = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = &row.text[at], .cap = row.length - at,
                                            .other = ORACLE_OPEN, .other_cap = EMBED_SIZEOF(ORACLE_OPEN));
        if (open == EMBED_NULL)
        {
            return 0;
        }
        const char *const first = open + ORACLE_MARK;
        // Explicit cast: the mark is inside the row
        const embed_word left = row.length - (embed_word)(first - row.text);
        const char *const close = EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = first, .cap = left,
                                             .other = ORACLE_CLOSE, .other_cap = EMBED_SIZEOF(ORACLE_CLOSE));
        if (close == EMBED_NULL)
        {
            return 0;
        }
        fields[field] = (OracleText){.text = first, .length = (embed_word)(close - first)};
        at = (embed_word)(close - row.text) + (ORACLE_MARK - 1u);
    }
    const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = fields[0].text, .cap = fields[0].length,
                                         .other = ORACLE_DIGITS, .other_cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((digits == 0u) || (digits != fields[0].length))
    {
        return 0;
    }
    // Explicit cast of an atomic number
    *number = (unsigned int)EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = fields[0].text, .end = EMBED_NULL);
    *shells = fields[2];
    return 1;
}

// The neutral atoms of the table, each the first row of its element with Z electrons. The rows go up with Z, and a core
// is thus there before the atom that names it. The answer is how many rows have an element
static unsigned int oracle_measured(const char *table, unsigned long long size, OracleState *states)
{
    unsigned int rows = 0u;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const char *const end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = &table[at], .cap = (embed_word)(size - at), .byte = '\n');
        const unsigned long long length = (end != EMBED_NULL) ? (unsigned long long)(end - &table[at]) : (size - at);
        const OracleText row = {.text = &table[at], .length = (embed_word)length};
        OracleText shells;
        unsigned int number = 0u;
        if (oracle_row(row, &number, &shells))
        {
            OracleState state;
            rows += 1u;
            if ((number != 0u) && (number <= ELEMENT_COUNT) && (states[number].source == ORACLE_NONE) &&
                oracle_occupation(shells, states, &state) && (oracle_electrons(&state) == number))
            {
                states[number] = state;
                states[number].source = ORACLE_MEASURED;
            }
        }
        at += length + 1ULL;
    }
    return rows;
}

static void oracle_predicted(OracleState *states)
{
    for (unsigned int number = ORACLE_PREDICTED; number <= ELEMENT_COUNT; number += 1u)
    {
        const char *const text = s_predicted[number - ORACLE_PREDICTED];
        const OracleText shells = {
            .text = text,
            .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR)};
        OracleState state;
        if ((states[number].source == ORACLE_NONE) && oracle_occupation(shells, states, &state) &&
            (oracle_electrons(&state) == number))
        {
            states[number] = state;
            states[number].source = ORACLE_CALCULATED;
        }
    }
}

static OracleState oracle_ideal(unsigned int number)
{
    ElementElectron electrons[ELEMENT_COUNT];
    OracleState state = {0};
    const unsigned int count = element_electrons(number, electrons);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        state.counts[electrons[at].principal][electrons[at].azimuthal] += 1u;
    }
    return state;
}

static int oracle_same(const OracleState *one, const OracleState *other)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->counts, .other = other->counts,
                      .bytes = EMBED_SIZEOF(one->counts)) == 0;
}

// the subshells of `state` that differ from those of `other`, in the order of the shells
static void oracle_differs(const OracleState *state, const OracleState *other, char cell[ELEMENT_CELL])
{
    VerbaLinea words = mmgr_line_over(cell, ELEMENT_CELL);
    int first = 1;
    for (unsigned int principal = 0u; principal < ORACLE_PRINCIPALS; principal += 1u)
    {
        for (unsigned int kind = 0u; kind < ORACLE_KINDS; kind += 1u)
        {
            const unsigned int count = state->counts[principal][kind];
            if ((count != 0u) && (count != other->counts[principal][kind]))
            {
                mmgr_line_put(&words, first ? "" : " ");
                mmgr_line_decimal(&words, principal, 1u);
                mmgr_line_ch(&words, ORACLE_KIND_LETTERS[kind]);
                mmgr_line_decimal(&words, count, 1u);
                first = 0;
            }
        }
    }
    (void)mmgr_line_finish(&words);
}

static void oracle_exceptions_put(VerbaLinea *line, const OracleState *states)
{
    mmgr_line_put(line, "\n  THE EXCEPTIONS, read off the disagreement instead of listed by hand.\n\n"
                        "         Z    source     ideal              ground state\n");
    for (unsigned int number = 1u; number <= ELEMENT_COUNT; number += 1u)
    {
        const OracleState ideal = oracle_ideal(number);
        if ((states[number].source != ORACLE_NONE) && !oracle_same(&ideal, &states[number]))
        {
            char cell[ELEMENT_CELL];
            mmgr_line_put(line, "    ");
            mmgr_line_put_columns(line, element_symbol(number), 5u);
            element_number_put(line, number, 5u);
            mmgr_line_put_columns(line, (states[number].source == ORACLE_MEASURED) ? "measured" : "predicted", 11u);
            oracle_differs(&ideal, &states[number], cell);
            mmgr_line_put_columns(line, cell, 19u);
            oracle_differs(&states[number], &ideal, cell);
            mmgr_line_put(line, cell);
            mmgr_line_ch(line, '\n');
        }
    }
}

// The counts of the two sources, and the elements with no configuration. The answer is how many have one
static unsigned int oracle_counts_put(VerbaLinea *line, const OracleState *states)
{
    OracleTally measured = {0};
    OracleTally predicted = {0};
    for (unsigned int number = 1u; number <= ELEMENT_COUNT; number += 1u)
    {
        const OracleState ideal = oracle_ideal(number);
        OracleTally *const tally = (states[number].source == ORACLE_MEASURED) ? &measured : &predicted;
        if (states[number].source != ORACLE_NONE)
        {
            const int same = oracle_same(&ideal, &states[number]);
            tally->agree += same ? 1u : 0u;
            tally->differ += same ? 0u : 1u;
        }
    }
    const unsigned int covered = measured.agree + measured.differ + predicted.agree + predicted.differ;
    mmgr_line_put(line, "\n  THE IDEAL AGAINST THE GROUND STATES.\n\n    ");
    mmgr_line_decimal(line, covered, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, ELEMENT_COUNT, 1u);
    mmgr_line_put(line, " elements covered: ");
    mmgr_line_decimal(line, measured.agree + measured.differ, 1u);
    mmgr_line_put(line, " measured through element 108, ");
    mmgr_line_decimal(line, predicted.agree + predicted.differ, 1u);
    mmgr_line_put(line, " predicted for 109 to 118\n    measured:  ");
    mmgr_line_decimal(line, measured.agree, 1u);
    mmgr_line_put(line, " agree with the ideal filling, ");
    mmgr_line_decimal(line, measured.differ, 1u);
    mmgr_line_put(line, " differ\n    predicted: ");
    mmgr_line_decimal(line, predicted.agree, 1u);
    mmgr_line_put(line, " agree, ");
    mmgr_line_decimal(line, predicted.differ, 1u);
    mmgr_line_put(line, " differ\n");
    if (covered < ELEMENT_COUNT)
    {
        mmgr_line_put(line, "    ");
        mmgr_line_decimal(line, ELEMENT_COUNT - covered, 1u);
        mmgr_line_put(line, " without a configuration accounting for its electrons:");
        for (unsigned int number = 1u; number <= ELEMENT_COUNT; number += 1u)
        {
            if (states[number].source == ORACLE_NONE)
            {
                mmgr_line_ch(line, ' ');
                mmgr_line_put(line, element_symbol(number));
            }
        }
        mmgr_line_ch(line, '\n');
    }
    return covered;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    OracleState states[ELEMENT_COUNT + 1u] = {0};
    unsigned long long size = 0ULL;
    const unsigned char *const table = platform_file_mapped(ORACLE_TABLE, &size);
    if (table == EMBED_NULL)
    {
        mmgr_line_put(line, "\n  no measured table at " ORACLE_TABLE
                            "\n  run utils/maint/data/fetch/fetch_nist_ground_states.py\n\n");
        return 1;
    }
    // Explicit cast of the bytes of the file to its text
    const unsigned int rows = oracle_measured((const char *)table, size, states);
    platform_file_unmapped(table, size);
    if (rows == 0u)
    {
        mmgr_line_put(line, "\n  the table parsed to zero elements. It is present but unreadable.\n\n");
        return 2;
    }
    oracle_predicted(states);
    const unsigned int covered = oracle_counts_put(line, states);
    oracle_exceptions_put(line, states);
    mmgr_line_put(line, "\n  max elements agree, the control; the disagreements are where an atom fills against\n"
                        "  the order the ideal follows. The predicted configurations are calculated, not measured,\n"
                        "  and the source column retains the two apart.\n\n");
    return (covered != 0u) ? 0 : 2;
}
