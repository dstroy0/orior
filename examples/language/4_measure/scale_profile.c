// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-035
//
// A text by what it gains at each distance, and not by one number. For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh scale_profile [corpora]
//
// A match against a window that grows still gains at 262,144 characters, in every text. Thus no single window holds a
// text, and the rate at one of them measures that choice. The sweep gives a curve in place of a number. It has how much
// a text knows at each distance, and how much each further distance adds.
//
// Is that curve a description of a language? The square of which character follows which puts one language from two
// unrelated places 0.0867 apart. It puts two languages from one place 0.0936 apart. Where a text came from counts for
// nearly as much as its language. If what a language gains at each distance belongs to the language, that margin gets
// wider. If it belongs to the subject or the translator, it does not.
//
// The rate of a shuffle comes off at every window. The estimator moves with the window on its own, and the text and its
// shuffle have that in the same amount.
#include "compute/instrument/match_rate/match_rate.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../language_sources.h"

#define SCALE_PLACE platform_place_g_program_owner
#define SCALE_CAP 700000u
#define SCALE_WINDOWS 5u
// the least symbols of a text: three of the widest window
#define SCALE_LEAST (3u * 131072u)
#define SCALE_SAMPLES 900u
#define SCALE_LONGEST 300u
#define SCALE_SEED 0x51F7u
// what a text knows at each window, then what each further window adds
#define SCALE_WIDTH ((2u * SCALE_WINDOWS) - 1u)
// the least languages that more than one place must have
#define SCALE_LANGUAGES_LEAST 5u

static const unsigned int s_windows[SCALE_WINDOWS] = {512u, 2048u, 8192u, 32768u, 131072u};

// the texts at 4 bytes a symbol, and their ranks
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

// The curve of a text over that of its shuffle. A rank stands for one symbol. Thus a match of ranks is a match of
// symbols. `context` is room for the shuffle. The text and its shuffle draw the same places
static int scale_curve(const SymbolRanking *ranking, const void *context, double *values)
{
    unsigned int *const shuffled = *(unsigned int *const *)context;
    Pcg64 draw;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = shuffled, .src = ranking->ranks,
               .bytes = (embed_word)ranking->count * EMBED_SIZEOF(unsigned int));
    pcg64_seeded(&draw, SCALE_SEED);
    pcg64_shuffled(&draw, shuffled, ranking->count);
    for (unsigned int at = 0u; at < SCALE_WINDOWS; at += 1u)
    {
        double live = 0.0;
        double dead = 0.0;
        MatchRateCfg cfg = {.symbols = ranking->ranks,
                            .count = ranking->count,
                            .window = s_windows[at],
                            .samples = SCALE_SAMPLES,
                            .longest = SCALE_LONGEST,
                            .draw = &draw};
        pcg64_seeded(&draw, SCALE_SEED);
        const int read = match_rate(&cfg, &live);
        cfg.symbols = shuffled;
        pcg64_seeded(&draw, SCALE_SEED);
        if (!read || !match_rate(&cfg, &dead))
        {
            return 0;
        }
        values[at] = dead - live;
    }
    for (unsigned int at = 1u; at < SCALE_WINDOWS; at += 1u)
    {
        values[SCALE_WINDOWS + at - 1u] = values[at] - values[at - 1u];
    }
    return 1;
}

static void scale_value_put(VerbaLinea *line, const char *label, double value, unsigned int decimals)
{
    mmgr_line_put(line, label);
    mmgr_line_fixed(line, value, decimals, 0u, EMBED_FALSE);
    mmgr_line_ch(line, '\n');
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    LanguageSources sources;
    if (!language_sources_read(&(LanguageSourcesCfg){
            .folder = folder, .cap = SCALE_CAP, .least = SCALE_LEAST, .place = SCALE_PLACE, .sources = &sources}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    for (unsigned int source = 0u; source < LANGUAGE_SOURCES; source += 1u)
    {
        unsigned int languages = 0u;
        for (unsigned int at = 0u; at < sources.group_count; at += 1u)
        {
            languages += (sources.groups[at].source == source) ? 1u : 0u;
        }
        mmgr_line_put(line, "  read ");
        mmgr_line_decimal(line, languages, 1u);
        mmgr_line_put(line, " languages from ");
        mmgr_line_put(line, language_sources_name(source));
        mmgr_line_ch(line, '\n');
    }
    if (sources.languages < SCALE_LANGUAGES_LEAST)
    {
        mmgr_line_put(line, "\n  only ");
        mmgr_line_decimal(line, sources.languages, 1u);
        mmgr_line_put(line, " languages are sourced from more than one place\n");
        return 0;
    }
    // Each cell lasts to the end of the program and grows with the corpora: the persistent tier
    const unsigned long long groups = sources.group_count;
    double *const values = (double *)platform_cell_cleared((groups + 1ULL) * SCALE_WIDTH, EMBED_SIZEOF(double),
                                                           SCALE_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const nearest = (unsigned int *)platform_cell_cleared(groups, EMBED_SIZEOF(unsigned int), SCALE_PLACE,
                                                                        PLATFORM_TIER_PERSISTENT);
    unsigned int *const shuffled = (unsigned int *)platform_cell_cleared(SCALE_CAP, EMBED_SIZEOF(unsigned int),
                                                                         SCALE_PLACE, PLATFORM_TIER_PERSISTENT);
    if ((values == EMBED_NULL) || (nearest == EMBED_NULL) || (shuffled == EMBED_NULL) ||
        !language_sources_measured(&sources, scale_curve, &shuffled, SCALE_WIDTH, values,
                                   &values[groups * SCALE_WIDTH]))
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    const LanguageSourcesJudged judged = language_sources_judged(&sources, values, SCALE_WIDTH, nearest);
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, sources.languages, 1u);
    mmgr_line_put(line, " languages sourced from more than one place\n");
    scale_value_put(line, "  one language read from two places      ", judged.same_language, 4u);
    scale_value_put(line, "  two languages read from one place      ", judged.same_source, 4u);
    scale_value_put(line, "  ratio, lower means it belongs to the language   ",
                    judged.same_language / judged.same_source, 3u);
    mmgr_line_put(line, "  matched its own language elsewhere     ");
    mmgr_line_decimal(line, judged.correct, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, judged.total, 1u);
    mmgr_line_put(line, "\n\n  which symbol follows which gave 0.926 and 44 of 100 on the same question\n");
    return 0;
}
