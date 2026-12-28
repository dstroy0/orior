// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-012
//
// More of the language for the measurement, for Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh deeper_web [corpora]
//
// source_or_language.c measures one language from two places against two languages from one place, and the margin is
// small. That can be a fact about languages, or a fact about the measurement.
//
// The square holds which of the 64 most common characters follows which, and those 4096 numbers stand for a whole
// language. It drops every relation longer than one character and the whole tail of the alphabet past rank 64. It drops
// the place of a character in a word, and all structure of words and morphemes.
//
// This program adds the one direction that gives back relations and not resolution. Pairs see one character back,
// triples see two, and runs of four see three. The habits of a language live at those lengths. They are the
// characters that can
// follow each other, the ends of its inflections, and the clusters that it forbids. The alphabet narrows as the order
// grows, which holds the count of numbers down. That is a choice, and it trades breadth for depth.
//
// The test is the same one. If the margin widens, the square threw the language away. If it does not, the language is
// only just there.
#include "platform/platform.h"

#include "../language_report.h"
#include "../language_sources.h"

#define DEEPER_PLACE platform_place_g_program_owner
#define DEEPER_RANKS 64u
#define DEEPER_ORDERS 7u
#define DEEPER_LANGUAGES_LEAST 5u

// The orders and their ranks. The numbers of an order are its ranks raised to it, and 64 characters at order four make
// sixteen million
static const SymbolWebOrder s_orders[DEEPER_ORDERS] = {{1u, 96u}, {2u, 48u}, {3u, 20u}, {4u, 11u},
                                                       {5u, 8u},  {6u, 6u},  {7u, 5u}};

// the texts, their ranks, and the runs of every order for each group, which take 1.5 MB a group
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

static int deeper_pairs(const SymbolRanking *ranking, const void *context, double *values)
{
    (void)context;
    return symbol_web(ranking, DEEPER_RANKS, values);
}

// the runs of the first orders, their count at `context`
static int deeper_runs(const SymbolRanking *ranking, const void *context, double *values)
{
    symbol_web_deep(ranking, s_orders, *(const unsigned int *)context, values);
    return 1;
}

static void deeper_judged_put(VerbaLinea *line, const char *label, const LanguageSourcesJudged *judged)
{
    mmgr_line_put(line, "  ");
    language_report_name(line, label, 26u);
    language_report_number(line, judged->same_language, 4u, 11u);
    mmgr_line_ch(line, ' ');
    language_report_number(line, judged->same_source, 4u, 11u);
    mmgr_line_ch(line, ' ');
    language_report_number(line, judged->same_language / judged->same_source, 3u, 9u);
    mmgr_line_ch(line, ' ');
    mmgr_line_decimal(line, judged->correct, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, judged->total, 1u);
    mmgr_line_ch(line, '\n');
}

static void deeper_heads_put(VerbaLinea *line, const char *const heads[5])
{
    mmgr_line_put(line, "  ");
    language_report_name(line, heads[0], 26u);
    language_report_name(line, heads[1], 11u);
    language_report_name(line, heads[2], 11u);
    language_report_name(line, heads[3], 9u);
    mmgr_line_put(line, heads[4]);
    mmgr_line_ch(line, '\n');
}

int program_main(int argc, char **argv)
{
    static const char *const heads[5] = {"reading", "one lang", "one source", "ratio", "matched"};
    static const char *const notes[5] = {"", "two places", "two langs", "lower wins", "own language"};
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    LanguageSources sources;
    if (!language_sources_read(&(LanguageSourcesCfg){.folder = folder,
                                                     .cap = LANGUAGE_SOURCES_CAP,
                                                     .least = LANGUAGE_SOURCES_LEAST,
                                                     .place = DEEPER_PLACE,
                                                     .sources = &sources}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    deeper_heads_put(line, heads);
    deeper_heads_put(line, notes);
    if (sources.languages < DEEPER_LANGUAGES_LEAST)
    {
        return 0;
    }
    // The widest measurement holds every order. Both cells last to the end of the program: the persistent tier
    const unsigned long long widest = symbol_web_deep_width(s_orders, DEEPER_ORDERS);
    const unsigned long long groups = sources.group_count;
    double *const values = (double *)platform_cell_cleared((groups + 1ULL) * widest, EMBED_SIZEOF(double), DEEPER_PLACE,
                                                           PLATFORM_TIER_PERSISTENT);
    unsigned int *const nearest = (unsigned int *)platform_cell_cleared(groups, EMBED_SIZEOF(unsigned int),
                                                                        DEEPER_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = (values != EMBED_NULL) && (nearest != EMBED_NULL);
    double *const room = ok ? &values[groups * widest] : EMBED_NULL;
    ok = ok && language_sources_measured(&sources, deeper_pairs, EMBED_NULL, DEEPER_RANKS * DEEPER_RANKS, values, room);
    if (ok)
    {
        const LanguageSourcesJudged judged =
            language_sources_judged(&sources, values, DEEPER_RANKS * DEEPER_RANKS, nearest);
        deeper_judged_put(line, "pairs of 64, as before", &judged);
    }
    // a sweep, so that a measurement says where a longer run stops to help
    for (unsigned int depth = 2u; ok && (depth <= DEEPER_ORDERS); depth += 1u)
    {
        // Explicit cast to the width of a measurement: the widest is 182,490 values
        const unsigned int width = (unsigned int)symbol_web_deep_width(s_orders, depth);
        ok = language_sources_measured(&sources, deeper_runs, &depth, width, values, room);
        if (ok)
        {
            const LanguageSourcesJudged judged = language_sources_judged(&sources, values, width, nearest);
            char label[32];
            VerbaLinea words = mmgr_line_over(label, EMBED_SIZEOF(label));
            mmgr_line_put(&words, "runs of one to ");
            mmgr_line_decimal(&words, s_orders[depth - 1u].order, 1u);
            (void)mmgr_line_finish(&words);
            deeper_judged_put(line, label, &judged);
        }
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    return 0;
}
