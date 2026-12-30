// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: PP-1-001
//
// An element as its electrons, each at an exact quantum state, and what a coarser reading of them loses.
//
//   Usage:  examples/particle_physics/build_particle_physics.sh an_atom_as_exact_shells [Z | symbol ...]
//
// A neutral atom has Z electrons at Z different states, by the exclusion of Pauli. The exact reading keeps the four
// numbers of a state, and the count of its states is Z. The other reading keeps the subshell. It writes 2p and drops
// the two numbers that separate the six electrons there.
//
// A check for two values at one address finds nothing on the coarse reading, as all six electrons have the one label.
// The loss shows only in the count of the states.
//
// The order here is the ideal one of element_ledger.h. A real atom can depart from it, and the oracle stage reads
// those.
#include "cellularum_laboro/cellularum_laboro.h"
#include "platform/platform.h"

#include "../element_sequence.h"

// the elements in detail where the command line names none
#define SHELLS_DETAIL 10u

typedef struct
{
    unsigned int states;
    unsigned int subshells;
    unsigned int contested;
} ShellsReading;

// each atom is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static void shells_label(const ElementElectron *electron, char label[ELEMENT_CELL])
{
    VerbaLinea words = mmgr_line_over(label, ELEMENT_CELL);
    // Explicit casts: the two numbers are at or above 0
    mmgr_line_decimal(&words, (unsigned int)electron->principal, 1u);
    mmgr_line_ch(&words, element_kind_letter((unsigned int)electron->azimuthal));
    (void)mmgr_line_finish(&words);
}

// The different states, the different subshells, and the subshells with two labels at one address
static ShellsReading shells_read(const ElementElectron *electrons, unsigned int count)
{
    ShellsReading reading = {0};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const ElementElectron *const one = &electrons[at];
        int state_new = 1;
        int subshell_new = 1;
        int differs = 0;
        char label[ELEMENT_CELL];
        shells_label(one, label);
        for (unsigned int before = 0u; before < at; before += 1u)
        {
            const ElementElectron *const other = &electrons[before];
            if ((one->principal == other->principal) && (one->azimuthal == other->azimuthal))
            {
                char other_label[ELEMENT_CELL];
                shells_label(other, other_label);
                subshell_new = 0;
                state_new =
                    state_new && !((one->magnetic == other->magnetic) && (one->doubled_spin == other->doubled_spin));
                differs = differs || !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = label, .cap = ELEMENT_CELL,
                                                 .other = other_label, .other_cap = ELEMENT_CELL);
            }
        }
        reading.states += state_new ? 1u : 0u;
        reading.subshells += subshell_new ? 1u : 0u;
        reading.contested += differs ? 1u : 0u;
    }
    return reading;
}

static void shells_element_put(VerbaLinea *line, unsigned int number)
{
    ElementElectron electrons[ELEMENT_COUNT];
    char label[ELEMENT_CELL];
    const unsigned int count = element_electrons(number, electrons);
    const ShellsReading reading = shells_read(electrons, count);
    shells_label(&electrons[(count != 0u) ? (count - 1u) : 0u], label);
    mmgr_line_put(line, "\n  ");
    mmgr_line_put_columns(line, element_symbol(number), 3u);
    mmgr_line_put(line, " Z=");
    mmgr_line_decimal(line, number, 1u);
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " electron(s)\n    exact states retained ");
    mmgr_line_decimal(line, reading.states, 1u);
    mmgr_line_put(line, ",  subshell states ");
    mmgr_line_decimal(line, reading.subshells, 1u);
    mmgr_line_put(line, ",  collapsed ");
    mmgr_line_decimal(line, count - reading.subshells, 1u);
    mmgr_line_put(line, "\n    contested by value on the collapsed reading: ");
    mmgr_line_decimal(line, reading.contested, 1u);
    mmgr_line_put(line, "\n    differentiating electron ");
    mmgr_line_put(line, label);
    mmgr_line_put(line, ", group signature ");
    element_signature_put(line, element_signature(number));
    mmgr_line_ch(line, '\n');
}

// The totals over the table and the census of the signatures. 1 where each element has Z states
static int shells_table_put(VerbaLinea *line)
{
    ElementCensusRow rows[ELEMENT_SIGNATURES];
    ElementElectron electrons[ELEMENT_COUNT];
    unsigned int held = 0u;
    unsigned int collapsed = 0u;
    unsigned int contested = 0u;
    for (unsigned int number = 1u; number <= ELEMENT_COUNT; number += 1u)
    {
        const unsigned int count = element_electrons(number, electrons);
        const ShellsReading reading = shells_read(electrons, count);
        held += (reading.states == count) ? 1u : 0u;
        collapsed += count - reading.subshells;
        contested += reading.contested;
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, ELEMENT_COUNT, 1u);
    mmgr_line_put(line, " element(s) represented, Z 1 to ");
    mmgr_line_decimal(line, ELEMENT_COUNT, 1u);
    mmgr_line_put(line, "\n  Pauli satisfied, Z distinct states, for ");
    mmgr_line_decimal(line, held, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, ELEMENT_COUNT, 1u);
    mmgr_line_put(line, " under the exact reading\n  the subshell reading collapsed ");
    mmgr_line_decimal(line, collapsed, 1u);
    mmgr_line_put(line, " electron states across the table,\n  and a value-comparing check flagged ");
    mmgr_line_decimal(line, contested, 1u);
    mmgr_line_put(line, " of them\n\n  group signatures, rarest first (magnitude = ");
    mmgr_line_decimal(line, ELEMENT_COUNT, 1u);
    mmgr_line_put(line, " - count):\n");
    const unsigned int count = element_census(rows);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(line, "    ");
        mmgr_line_put_columns(line, rows[at].text, 8u);
        mmgr_line_put(line, " count ");
        element_number_put(line, rows[at].count, 3u);
        mmgr_line_put(line, "  magnitude ");
        mmgr_line_decimal(line, ELEMENT_COUNT - rows[at].count, 1u);
        mmgr_line_ch(line, '\n');
    }
    return held == ELEMENT_COUNT;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    unsigned int numbers[ELEMENT_COUNT];
    const unsigned int named = element_words(argc, argv, numbers, ELEMENT_COUNT);
    const unsigned int count = (named != 0u) ? named : SHELLS_DETAIL;
    mmgr_line_put(line, "\n  Each element read twice. The exact reading retains every electron at its own quantum\n"
                        "  state. The subshell reading retains 2p, which drops the numbers that separate its six\n"
                        "  electrons, and the loss is a count the labels never report.\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        shells_element_put(line, (named != 0u) ? numbers[at] : (at + 1u));
    }
    const int held = shells_table_put(line);
    mmgr_line_ch(line, '\n');
    return held ? 0 : 1;
}
