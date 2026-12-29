// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: SND-4-003
//
// One filter on four noises: it takes off the part that does not agree with what the signal has in common with itself.
//
//   Usage:  examples/sound/build_sound.sh noise_removed_to_the_bit
//
// The program reads no corpus. A test of a share of 100% needs the true signal, and thus each noise goes on a signal
// from this program. The four noises and their methods are in noise_hum.c, noise_impulse.c, noise_motif.c and
// noise_outlier.c.
//
// A share of 100% on one noise shows only that the arithmetic is exact. Each row thus has a second method, a wrong one
// for its noise, and its share must be below that. Each row also has two routes that agree, and a wrong route that does
// not. A signal with no noise must come back as it was. A drawn null and one floor or two complete the row.
#include "platform/platform.h"

#include "../noise_rows.h"

#define SWEEP_ROWS 4u
#define SWEEP_COLUMNS 6u

static const unsigned int s_columns[SWEEP_COLUMNS] = {20u, 27u, 10u, 10u, 25u, 0u};

// the rows are static, and the pool holds the work of the exact numbers
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 24u;
}

static void sweep_share_put(VerbaLinea *line, const ExactRational *share, unsigned int columns)
{
    char cell[32];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    noise_share_put(&words, share);
    (void)mmgr_line_finish(&words);
    mmgr_line_put_columns(line, cell, columns);
}

static void sweep_table_put(VerbaLinea *line, const NoiseRow *rows)
{
    static const char *const s_titles[SWEEP_COLUMNS] = {"noise type", "reference used",  "NRR",
                                                        "floor",      "wrong reference", "NRR(wrong)"};
    mmgr_line_put(line, "  === the sweep ===\n  ");
    for (unsigned int column = 0u; column < SWEEP_COLUMNS; column += 1u)
    {
        mmgr_line_put_columns(line, s_titles[column], s_columns[column]);
    }
    mmgr_line_ch(line, '\n');
    for (unsigned int row = 0u; row < SWEEP_ROWS; row += 1u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, rows[row].name, s_columns[0]);
        mmgr_line_put_columns(line, rows[row].reference, s_columns[1]);
        sweep_share_put(line, &rows[row].removed, s_columns[2]);
        sweep_share_put(line, &rows[row].floor, s_columns[3]);
        mmgr_line_put_columns(line, rows[row].wrong_reference, s_columns[4]);
        sweep_share_put(line, &rows[row].wrong, s_columns[5]);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n  the wrong-reference column is here so the matched 100% cannot be read alone: the same\n"
                        "  signal through another noise's reference does not reach 100%.\n\n");
}

static void sweep_floor_put(VerbaLinea *line, const NoiseFloor *floor)
{
    mmgr_line_put(line, "    floor sweep (");
    mmgr_line_put(line, floor->label);
    mmgr_line_put(line, "):\n");
    for (unsigned int step = 0u; step < floor->steps; step += 1u)
    {
        char cell[16];
        VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_decimal(&words, floor->parameters[step], 1u);
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, "      ");
        mmgr_line_put_columns(line, cell, 7u);
        mmgr_line_put(line, "-> ");
        noise_share_put(line, &floor->shares[step]);
        mmgr_line_ch(line, '\n');
    }
}

static void sweep_evidence_put(VerbaLinea *line, const NoiseRow *row)
{
    mmgr_line_put(line, "\n  ");
    mmgr_line_put(line, row->name);
    mmgr_line_put(line, " -- reference ");
    mmgr_line_put(line, row->reference);
    mmgr_line_put(line, "\n    two routes: ");
    mmgr_line_put(line, row->routes[0]);
    mmgr_line_put(line, " vs ");
    mmgr_line_put(line, row->routes[1]);
    mmgr_line_put(line, " agree bit-exact: ");
    mmgr_line_put(line, row->agree ? "True" : "False");
    mmgr_line_put(line, "; a broken route splits: ");
    mmgr_line_put(line, row->splits ? "True" : "False");
    mmgr_line_put(line, "\n    no noise: a clean signal comes back untouched: ");
    mmgr_line_put(line, row->untouched ? "True" : "False");
    mmgr_line_put(line, "\n    drawn null: ");
    mmgr_line_put(line, row->null);
    mmgr_line_ch(line, '\n');
    for (unsigned int at = 0u; at < NOISE_FLOORS; at += 1u)
    {
        if (row->floors[at].steps != 0u)
        {
            sweep_floor_put(line, &row->floors[at]);
        }
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    static NoiseRow s_rows[SWEEP_ROWS];
    VerbaLinea *const line = platform_line_out();
    const ExactRational whole = exact_rational(1LL, 1LL);
    int ok = 1;
    noise_hum(&s_rows[0]);
    if (!noise_impulse(&s_rows[1]))
    {
        mmgr_line_put(line, "  the pool has no room for the exact period\n");
        return 1;
    }
    noise_motif(&s_rows[2]);
    noise_outlier(&s_rows[3]);
    mmgr_line_put(line, "  one filter, four noises: reject the component the target's invariant does not share\n"
                        "  seed=0x50D1; periods, radii, windows and shuffle counts declared per method\n\n");
    sweep_table_put(line, s_rows);
    mmgr_line_put(line, "  === the evidence, per method ===\n");
    for (unsigned int row = 0u; row < SWEEP_ROWS; row += 1u)
    {
        ok = ok && (exact_rational_order(&s_rows[row].removed, &whole) == 0) && s_rows[row].agree &&
             s_rows[row].splits && s_rows[row].untouched;
        sweep_evidence_put(line, &s_rows[row]);
    }
    mmgr_line_put(line, "\n  every matched NRR is 100% because each control's noise is identifiable as separate\n"
                        "  from its target; the routes agree and a broken one splits. The agreement is\n"
                        "  evidence; the null is drawn instead of assumed; and the floor is a sweep because a floor\n"
                        "  that moves with a parameter is a different claim from one quoted at a single setting.\n");
    return ok ? 0 : 1;
}
