// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-034
//
// Does a procedure leave a mark of its own on the text? For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh register_bands [corpora]
//
// Four types of text differ in one thing: how much of a procedure they are, and how formal they are.
//
// - Source code is a procedure for a machine that cannot ask, and that does exactly what the text says.
// - The books for rulers are procedures at the scale of a campaign, for a reader long gone.
// - Cookery is a procedure at the scale of a kitchen, with measures that no one knows now.
// - Narrative is no procedure.
//
// If a procedure leaves a mark that does not depend on form, the two informal bands sit between the code and the
// narrative. If only form separates texts, they sit with the narrative, as all three are ordinary prose of their time.
//
// The comparison stays inside one language where it can. The French cookery stands apart in the report for that
// reason. A difference between it and the English books is a difference of language first.
//
// One thing stays in all of it: who the authors were. A cook of a king wrote the cookery of 1390, a general wrote the
// manual on campaigns, and the advice for princes was for a prince. Every text here comes from people who learned to
// write. They are a small and unusual part of any society, and no measurement of these texts reaches the others.
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"

#include "../language_report.h"

#define BANDS_PLACE platform_place_g_program_owner
#define BANDS_CAP 300000u
#define BANDS_TEXT_LEAST 80000u
#define BANDS_RANKS 48u
#define BANDS_WIDTH (BANDS_RANKS * BANDS_RANKS)
#define BANDS_COUNT 5u
// the bands of one language, which come first, and the fewest of them for a comparison
#define BANDS_INSIDE 4u
#define BANDS_LEAST 3u
#define BANDS_CODE 0u
#define BANDS_NARRATIVE 3u

// a band, the prefix of its files, and 1 where they hold bytes
typedef struct
{
    const char *name;
    const char *prefix;
    int bytes;
} BandsBand;

static const BandsBand s_bands[BANDS_COUNT] = {{"code", "csource_", 1},
                                               {"rulers", "rule_", 0},
                                               {"cookery", "recipe_", 0},
                                               {"narrative", "english_", 0},
                                               {"cookery, french", "frecipe_", 0}};

// the squares of the texts of a band, their count and their mean
typedef struct
{
    double *webs;
    unsigned int count;
    double mean[BANDS_WIDTH];
} BandsHeld;

// the texts of a band at 4 bytes a symbol, the ranks of one, and a square for each text
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// The squares of one band. 1, or 0 where the texts do not read or the pool cannot meet a cell
static int bands_read(const char *folder, const BandsBand *band, BandsHeld *held)
{
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = band->prefix,
                                           .bytes = band->bytes,
                                           .cap = BANDS_CAP,
                                           .least = BANDS_TEXT_LEAST,
                                           .place = BANDS_PLACE,
                                           .corpus = &corpus}))
    {
        return 0;
    }
    // The squares last to the end of the program and grow with the corpus: the persistent tier
    held->webs = (double *)platform_cell_cleared(((unsigned long long)corpus.text_count + 1ULL) * BANDS_WIDTH,
                                                 EMBED_SIZEOF(double), BANDS_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = held->webs != EMBED_NULL;
    for (unsigned int at = 0u; ok && (at < corpus.text_count); at += 1u)
    {
        double *const web = &held->webs[(unsigned long long)held->count * BANDS_WIDTH];
        const int made =
            language_report_web(corpus.texts[at].symbols, corpus.texts[at].count, BANDS_RANKS, BANDS_PLACE, web);
        ok = made != LANGUAGE_WEB_NO_ROOM;
        for (unsigned int value = 0u; (made == LANGUAGE_WEB_MADE) && (value < BANDS_WIDTH); value += 1u)
        {
            held->mean[value] += web[value];
        }
        held->count += (made == LANGUAGE_WEB_MADE) ? 1u : 0u;
    }
    for (unsigned int value = 0u; (held->count != 0u) && (value < BANDS_WIDTH); value += 1u)
    {
        held->mean[value] /= (double)held->count;
    }
    text_corpus_released(&corpus);
    return ok;
}

// the mean distance between two texts of a band, which says whether the band holds together
static double bands_spread(const BandsHeld *held)
{
    double sum = 0.0;
    unsigned int pairs = 0u;
    for (unsigned int one = 0u; one < held->count; one += 1u)
    {
        for (unsigned int other = one + 1u; other < held->count; other += 1u)
        {
            sum += symbol_web_distance(&held->webs[(unsigned long long)one * BANDS_WIDTH],
                                       &held->webs[(unsigned long long)other * BANDS_WIDTH], BANDS_WIDTH);
            pairs += 1u;
        }
    }
    return sum / (double)pairs;
}

static void bands_spreads_put(VerbaLinea *line, const LanguageFamilyCfg *field, const BandsHeld *held,
                              const unsigned int *band_of)
{
    mmgr_line_put(line, "\n  ");
    language_report_name(line, "band", 18u);
    language_report_name(line, "spread inside", 14u);
    mmgr_line_put(line, "nearest other band\n");
    for (unsigned int row = 0u; row < field->row_count; row += 1u)
    {
        if (held[band_of[row]].count < 2u)
        {
            continue;
        }
        const unsigned int nearest = language_family_nearest(field, row);
        mmgr_line_put(line, "  ");
        language_report_name(line, field->rows[row].name, 18u);
        language_report_number(line, bands_spread(&held[band_of[row]]), 4u, 14u);
        mmgr_line_ch(line, ' ');
        mmgr_line_put(line, field->rows[nearest].name);
        mmgr_line_put(line, " at ");
        mmgr_line_fixed(line, language_report_apart(field, row, nearest), 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
}

// where each other band is on the way from the code to the narrative
static void bands_way_put(VerbaLinea *line, const BandsHeld *held)
{
    const double *const code = held[BANDS_CODE].mean;
    const double *const narrative = held[BANDS_NARRATIVE].mean;
    const double span = symbol_web_distance(code, narrative, BANDS_WIDTH);
    mmgr_line_put(line, "\n  where each band falls between code and narrative, as a share of the way\n");
    for (unsigned int band = 0u; band < BANDS_COUNT; band += 1u)
    {
        if ((held[band].count == 0u) || (band == BANDS_CODE) || (band == BANDS_NARRATIVE))
        {
            continue;
        }
        const double to_code = symbol_web_distance(held[band].mean, code, BANDS_WIDTH);
        const double to_narrative = symbol_web_distance(held[band].mean, narrative, BANDS_WIDTH);
        mmgr_line_put(line, "  ");
        language_report_name(line, s_bands[band].name, 18u);
        mmgr_line_fixed(line, to_code / (to_code + to_narrative), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " of the way from code to narrative, span ");
        mmgr_line_fixed(line, span, 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    // The bands last to the end of the program, past the cells of each text: the persistent tier
    BandsHeld *const held = (BandsHeld *)platform_cell_cleared(BANDS_COUNT, EMBED_SIZEOF(BandsHeld), BANDS_PLACE,
                                                               PLATFORM_TIER_PERSISTENT);
    int ok = held != EMBED_NULL;
    for (unsigned int band = 0u; ok && (band < BANDS_COUNT); band += 1u)
    {
        ok = bands_read(folder, &s_bands[band], &held[band]);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the texts did not read, or the pool cannot hold the measurement\n");
        return 1;
    }
    LanguageFamilyRow rows[BANDS_INSIDE];
    unsigned int band_of[BANDS_INSIDE];
    unsigned int inside = 0u;
    mmgr_line_put(line, "  ");
    language_report_name(line, "band", 18u);
    mmgr_line_put(line, "texts\n");
    for (unsigned int band = 0u; band < BANDS_COUNT; band += 1u)
    {
        if (held[band].count == 0u)
        {
            continue;
        }
        mmgr_line_put(line, "  ");
        language_report_name(line, s_bands[band].name, 18u);
        mmgr_line_decimal(line, held[band].count, 1u);
        mmgr_line_ch(line, '\n');
        if (band < BANDS_INSIDE)
        {
            rows[inside] = (LanguageFamilyRow){.name = s_bands[band].name, .values = held[band].mean};
            band_of[inside] = band;
            inside += 1u;
        }
    }
    if (inside < BANDS_LEAST)
    {
        mmgr_line_put(line, "\n  too few bands to compare\n");
        return 0;
    }
    const LanguageFamilyCfg field = {.rows = rows, .row_count = inside, .width = BANDS_WIDTH};
    mmgr_line_put(line, "\n  how far each band sits from the others\n");
    language_report_table(line, &field, 18u, 16u);
    bands_spreads_put(line, &field, held, band_of);
    if ((held[BANDS_CODE].count != 0u) && (held[BANDS_NARRATIVE].count != 0u))
    {
        bands_way_put(line, held);
    }
    return 0;
}
