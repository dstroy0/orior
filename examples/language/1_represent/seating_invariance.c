// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-1-005
//
// Does the bit volume measure a corpus, or the numbers that its symbols have? For Section 4.2 of
// theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh seating_invariance [corpora]
//
// Three times a free parameter came in, and the measurement followed it and not the corpus. One was a dimension for
// each domain, and one was a ceiling for a sweep with no bound. The third is the number of each symbol.
//
// The bit volume takes the Gray code of those numbers, and two values one apart then differ in one bit. That says
// something only where one apart did before. A level of gray, the amplitude of a sound and a code of ASCII have that
// order. A number in the order of first appearance does not.
//
// The corpora with the strongest values are those whose bytes have a real order. The ones near zero are those that this
// work numbered. The program measures each corpus with its own numbers, and then with drawn numbers for the same
// symbols. Those keep every frequency and every place, and change only which number a symbol has.
//
// If the value holds, the numbers were not in the measurement, and the earlier result is about the corpora. If it
// falls, the volume follows an order that someone made up. Then no row of it across corpora says anything.
#include "base/arith/arith.h"
#include "compute/instrument/bit_volume/bit_volume.h"
#include "compute/instrument/pcg64/pcg64.h"
#include "platform/platform.h"

#include "../language_report.h"

#define SEATING_PLACE platform_place_g_program_owner
#define SEATING_CORPORA 9u
// the most symbols of a corpus, and the least
#define SEATING_CAP 120000u
#define SEATING_LEAST 20000u
#define SEATING_WIDTH 32u
#define SEATING_SEED 0x51F7u
#define SEATING_VALUES 256u
#define SEATING_DRAWS 8u
#define SEATING_DRAWS_LEAST 3u
// the deviations of the drawn numbers inside which a value belongs to the corpus
#define SEATING_HOLDS 3.0

static const char *const s_corpora[SEATING_CORPORA] = {
    "art_hokusai",        "art_starry",          "art_vermeer", "csource_formal",        "env_voc_human_speech",
    "voc_whale_humpback", "english_1813_austen", "greek_iliad", "monkey_a08_d18_uniform"};

// a corpus and its copy at 4 bytes a symbol, and the drawn places of its bits
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 26u;
}

// The bytes of a corpus into `values`, and the count of them. It is 0 where the file is not there
static unsigned int seating_read(const char *folder, const char *name, unsigned int *values, int *present)
{
    char path[TEXT_CORPUS_PATH];
    unsigned long long size = 0ULL;
    VerbaLinea line = mmgr_line_over(path, TEXT_CORPUS_PATH);
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, ".sym");
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    const unsigned char *const bytes = formed ? platform_file_mapped(path, &size) : EMBED_NULL;
    *present = bytes != EMBED_NULL;
    if (bytes == EMBED_NULL)
    {
        return 0u;
    }
    // Explicit cast of a count that the cap bounds
    const unsigned int count = (size < SEATING_CAP) ? (unsigned int)size : SEATING_CAP;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        values[at] = bytes[at];
    }
    platform_file_unmapped(bytes, size);
    return count;
}

// The excess of the corpus under drawn numbers into `excesses`, and their count, or -1 where the pool cannot meet a
// cell
static int seating_drawn(const BitVolumeCfg *given, Pcg64 *draw, unsigned int *drawn, double *excesses)
{
    int held = 0;
    BitVolumeCfg cfg = *given;
    cfg.values = drawn;
    for (unsigned int at = 0u; (held >= 0) && (at < SEATING_DRAWS); at += 1u)
    {
        unsigned int seats[SEATING_VALUES];
        for (unsigned int value = 0u; value < SEATING_VALUES; value += 1u)
        {
            seats[value] = value;
        }
        pcg64_shuffled(draw, seats, SEATING_VALUES);
        for (unsigned int symbol = 0u; symbol < given->count; symbol += 1u)
        {
            drawn[symbol] = seats[given->values[symbol]];
        }
        const BitVolumeAnswer answer = bit_volume_excess(&cfg, &excesses[held]);
        held += (answer == BIT_VOLUME_MADE) ? 1 : 0;
        held = (answer == BIT_VOLUME_NO_ROOM) ? -1 : held;
    }
    return held;
}

static void seating_put(VerbaLinea *line, const char *name, double given, const double *excesses, unsigned int count)
{
    double mean = 0.0;
    double squares = 0.0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mean += excesses[at] / (double)count;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        squares += (excesses[at] - mean) * (excesses[at] - mean);
    }
    const double deviation = arith_root(squares / (double)count);
    char cell[64];
    VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
    mmgr_line_fixed(&words, mean, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(&words, ", ");
    mmgr_line_fixed(&words, deviation, 4u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "  ");
    language_report_name(line, name, 26u);
    language_report_number(line, given, 4u, 12u);
    mmgr_line_ch(line, ' ');
    language_report_name(line, cell, 22u);
    // A value inside the spread of the drawn numbers belongs to the corpus. One far outside it came from the numbers
    if ((deviation > 0.0) && ((arith_abs(given - mean) / deviation) < SEATING_HOLDS))
    {
        mmgr_line_put(line, "holds\n");
        return;
    }
    mmgr_line_put(line, "numbering, ");
    if (deviation > 0.0)
    {
        mmgr_line_fixed(line, arith_abs(given - mean) / deviation, 1u, 0u, EMBED_FALSE);
    }
    else
    {
        mmgr_line_put(line, "inf");
    }
    mmgr_line_put(line, " sd out\n");
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    // Both cells last to the end of the program, past the cells of each measurement: the persistent tier
    unsigned int *const values = (unsigned int *)platform_cell_cleared(2ULL * SEATING_CAP, EMBED_SIZEOF(unsigned int),
                                                                       SEATING_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = values != EMBED_NULL;
    Pcg64 draw;
    pcg64_seeded(&draw, SEATING_SEED);
    mmgr_line_put(line, "  ");
    language_report_name(line, "corpus", 26u);
    language_report_name(line, "as numbered", 12u);
    language_report_name(line, "renumbered mean, sd", 22u);
    mmgr_line_put(line, "verdict\n");
    for (unsigned int at = 0u; ok && (at < SEATING_CORPORA); at += 1u)
    {
        int present = 0;
        double given = 0.0;
        double excesses[SEATING_DRAWS] = {0.0};
        const unsigned int count = seating_read(folder, s_corpora[at], values, &present);
        if (!present)
        {
            mmgr_line_put(line, "  ");
            language_report_name(line, s_corpora[at], 26u);
            mmgr_line_put(line, "not present\n");
            continue;
        }
        if (count < SEATING_LEAST)
        {
            continue;
        }
        const BitVolumeCfg cfg = {
            .values = values, .count = count, .width = SEATING_WIDTH, .seed = SEATING_SEED, .place = SEATING_PLACE};
        const BitVolumeAnswer answer = bit_volume_excess(&cfg, &given);
        const int held =
            (answer == BIT_VOLUME_MADE) ? seating_drawn(&cfg, &draw, &values[SEATING_CAP], excesses) : (int)answer;
        ok = held >= 0;
        if (held >= (int)SEATING_DRAWS_LEAST)
        {
            seating_put(line, s_corpora[at], given, excesses, (unsigned int)held);
        }
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    return 0;
}
