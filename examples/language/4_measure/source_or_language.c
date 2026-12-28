// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-038
//
// Does the measurement belong to a language, or to where the text came from? For Section 4.13 of
// theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh source_or_language [corpora]
//
// Four places that share nothing hold several languages: novels, an encyclopedia, and two works in many translations.
// The subject, the century, the translator and the type of writing all differ.
//
// If the measurement belongs to a language, one language from a novel and from an encyclopedia is closer than two
// languages from one place. If it belongs to the source, the articles of every language stand together and the novels
// stand together, and the languages do not separate.
//
// The program measures both distances on the same texts and reports them side by side. The answer is the smaller one,
// and it needs no threshold.
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../language_report.h"
#include "../language_sources.h"

#define SOURCE_PLACE platform_place_g_program_owner
#define SOURCE_RANKS 64u
#define SOURCE_WIDTH (SOURCE_RANKS * SOURCE_RANKS)
// the least languages that more than one place must have
#define SOURCE_LANGUAGES_LEAST 5u
// the most wrong matches that the report prints
#define SOURCE_WRONG_MOST 10u

// the places in the order of their names
static const unsigned int s_named[LANGUAGE_SOURCES] = {3u, 0u, 1u, 2u};

// the texts at 4 bytes a symbol, their ranks, and a square for each group
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 29u;
}

static int source_web(const SymbolRanking *ranking, const void *context, double *values)
{
    (void)context;
    return symbol_web(ranking, SOURCE_RANKS, values);
}

// The groups whose language more than one place has, in the order of the languages, into `order`. The count of them
static unsigned int source_order(const LanguageSources *sources, LanguageFamilyRow *order, LanguageFamilyRow *spare)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < sources->group_count; at += 1u)
    {
        if (sources->groups[at].several)
        {
            order[count] = (LanguageFamilyRow){.name = sources->groups[at].language};
            count += 1u;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = order, .bytes = EMBED_SIZEOF(LanguageFamilyRow), .scratch = spare,
                     .count = (embed_word)count, .order = language_report_row_order);
    return count;
}

// each language that more than one place has, with the names of its places
static void source_languages_put(VerbaLinea *line, const LanguageSources *sources, const LanguageFamilyRow *order,
                                 unsigned int count)
{
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, sources->languages, 1u);
    mmgr_line_put(line, " languages are sourced from more than one place\n  ");
    language_report_name(line, "language", 16u);
    mmgr_line_put(line, "sourced from\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((at != 0u) && (language_report_row_order(&order[at - 1u], &order[at]) == 0))
        {
            continue;
        }
        mmgr_line_put(line, "  ");
        language_report_name(line, order[at].name, 16u);
        const LanguageSourceGroup named = {.language = order[at].name};
        const char *between = "";
        for (unsigned int place = 0u; place < LANGUAGE_SOURCES; place += 1u)
        {
            for (unsigned int group = 0u; group < sources->group_count; group += 1u)
            {
                if ((sources->groups[group].source == s_named[place]) &&
                    language_sources_same(&named, &sources->groups[group]))
                {
                    mmgr_line_put(line, between);
                    mmgr_line_put(line, language_sources_name(s_named[place]));
                    between = ", ";
                }
            }
        }
        mmgr_line_ch(line, '\n');
    }
}

static void source_mean_put(VerbaLinea *line, const char *label, double mean, unsigned int pairs)
{
    mmgr_line_put(line, label);
    mmgr_line_fixed(line, mean, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " over ");
    mmgr_line_decimal(line, pairs, 1u);
    mmgr_line_put(line, " pairs\n");
}

static void source_wrong_put(VerbaLinea *line, const LanguageSources *sources, const unsigned int *nearest)
{
    unsigned int put = 0u;
    for (unsigned int place = 0u; place < LANGUAGE_SOURCES; place += 1u)
    {
        for (unsigned int at = 0u; (at < sources->group_count) && (put < SOURCE_WRONG_MOST); at += 1u)
        {
            const LanguageSourceGroup *const group = &sources->groups[at];
            if ((group->source != s_named[place]) || !group->several || (nearest[at] == sources->group_count) ||
                language_sources_same(group, &sources->groups[nearest[at]]))
            {
                continue;
            }
            mmgr_line_put(line, "    ");
            language_report_name(line, group->language, 14u);
            mmgr_line_put(line, "from ");
            language_report_name(line, language_sources_name(group->source), 14u);
            mmgr_line_put(line, "matched ");
            language_report_name(line, sources->groups[nearest[at]].language, 14u);
            mmgr_line_put(line, "from ");
            mmgr_line_put(line, language_sources_name(sources->groups[nearest[at]].source));
            mmgr_line_ch(line, '\n');
            put += 1u;
        }
    }
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    LanguageSources sources;
    if (!language_sources_read(&(LanguageSourcesCfg){.folder = folder,
                                                     .cap = LANGUAGE_SOURCES_CAP,
                                                     .least = LANGUAGE_SOURCES_LEAST,
                                                     .place = SOURCE_PLACE,
                                                     .sources = &sources}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    if (sources.languages < SOURCE_LANGUAGES_LEAST)
    {
        mmgr_line_put(line, "  only ");
        mmgr_line_decimal(line, sources.languages, 1u);
        mmgr_line_put(line, " languages are sourced from more than one place\n");
        return 0;
    }
    // Each cell lasts to the end of the program and grows with the corpora: the persistent tier
    const unsigned long long groups = sources.group_count;
    double *const values = (double *)platform_cell_cleared((groups + 1ULL) * SOURCE_WIDTH, EMBED_SIZEOF(double),
                                                           SOURCE_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const nearest = (unsigned int *)platform_cell_cleared(groups, EMBED_SIZEOF(unsigned int),
                                                                        SOURCE_PLACE, PLATFORM_TIER_PERSISTENT);
    LanguageFamilyRow *const order = (LanguageFamilyRow *)platform_cell_cleared(
        groups * 2ULL, EMBED_SIZEOF(LanguageFamilyRow), SOURCE_PLACE, PLATFORM_TIER_PERSISTENT);
    if ((values == EMBED_NULL) || (nearest == EMBED_NULL) || (order == EMBED_NULL) ||
        !language_sources_measured(&sources, source_web, EMBED_NULL, SOURCE_WIDTH, values,
                                   &values[groups * SOURCE_WIDTH]))
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    source_languages_put(line, &sources, order, source_order(&sources, order, &order[groups]));
    const LanguageSourcesJudged judged = language_sources_judged(&sources, values, SOURCE_WIDTH, nearest);
    source_mean_put(line, "\n  one language read from two places      ", judged.same_language,
                    judged.same_language_pairs);
    source_mean_put(line, "  two languages read from one place      ", judged.same_source, judged.same_source_pairs);
    mmgr_line_put(line, "  the smaller of those is what the reading belongs to\n\n  ");
    mmgr_line_decimal(line, judged.correct, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, judged.total, 1u);
    mmgr_line_put(line, " readings match their own language somewhere else first\n");
    source_wrong_put(line, &sources, nearest);
    return 0;
}
