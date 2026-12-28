// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// language_sources.c: the texts of the four places, their mean measurements and the two distances
#include "language_sources.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "memoria_operor/memoria_operor.h"

#define LANGUAGE_SOURCES_LEAST 70000u

// a place, the prefix of its files, and 1 where their names carry a number
typedef struct
{
    const char *name;
    const char *prefix;
    int numbered;
} LanguageSource;

static const LanguageSource s_sources[LANGUAGE_SOURCES] = {
    {"books", "lang_", 1}, {"encyclopedia", "wiki_", 1}, {"one work", "para_", 0}, {"another work", "para2_", 0}};

const char *language_sources_name(unsigned int source)
{
    return s_sources[source].name;
}

int language_sources_same(const LanguageSourceGroup *one, const LanguageSourceGroup *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one->language, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                      .other = other->language, .other_cap = PLATFORM_TEXT_TO_TERMINATOR)
               ? 1
               : 0;
}

// The rankings and the groups of one corpus after the ones that are there. The texts of a language stand together, as
// the names are in order
static int language_sources_taken(const TextCorpus *corpus, unsigned int source, unsigned int place,
                                  LanguageSources *sources)
{
    for (unsigned int at = 0u; at < corpus->text_count; at += 1u)
    {
        const TextCorpusText *const text = &corpus->texts[at];
        if (!symbol_ranking_made(&(SymbolRankingCfg){.symbols = text->symbols,
                                                     .count = text->count,
                                                     .place = place,
                                                     .ranking = &sources->rankings[sources->ranking_count]}))
        {
            return 0;
        }
        if ((at == 0u) || (corpus->texts[at - 1u].language != text->language))
        {
            sources->groups[sources->group_count] =
                (LanguageSourceGroup){.language = corpus->languages[text->language].name,
                                      .source = source,
                                      .first = sources->ranking_count};
            sources->group_count += 1u;
        }
        sources->groups[sources->group_count - 1u].count += 1u;
        sources->ranking_count += 1u;
    }
    return 1;
}

static void language_sources_counted(LanguageSources *sources)
{
    for (unsigned int one = 0u; one < sources->group_count; one += 1u)
    {
        int first = 1;
        for (unsigned int other = 0u; other < sources->group_count; other += 1u)
        {
            const int same = (other != one) && language_sources_same(&sources->groups[one], &sources->groups[other]);
            sources->groups[one].several = sources->groups[one].several || same;
            first = first && !(same && (other < one));
        }
        sources->languages += (first && sources->groups[one].several) ? 1u : 0u;
    }
}

int language_sources_read(const char *folder, unsigned int place, LanguageSources *sources)
{
    TextCorpus corpora[LANGUAGE_SOURCES];
    unsigned int texts = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sources, .bytes = EMBED_SIZEOF(*sources), .val = 0u);
    for (unsigned int source = 0u; source < LANGUAGE_SOURCES; source += 1u)
    {
        if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                               .prefix = s_sources[source].prefix,
                                               .numbered = s_sources[source].numbered,
                                               .cap = TEXT_CORPUS_CAP,
                                               .least = LANGUAGE_SOURCES_LEAST,
                                               .skip = TEXT_CORPUS_SKIP,
                                               .place = place,
                                               .corpus = &corpora[source]}))
        {
            return 0;
        }
        texts += corpora[source].text_count;
    }
    if (texts == 0u)
    {
        return 1;
    }
    // Both cells last to the end of the program and grow with the corpora: the persistent tier
    sources->rankings = (SymbolRanking *)platform_cell_cleared(texts, EMBED_SIZEOF(SymbolRanking), place,
                                                               PLATFORM_TIER_PERSISTENT);
    sources->groups = (LanguageSourceGroup *)platform_cell_cleared(texts, EMBED_SIZEOF(LanguageSourceGroup), place,
                                                                   PLATFORM_TIER_PERSISTENT);
    int ok = (sources->rankings != EMBED_NULL) && (sources->groups != EMBED_NULL);
    for (unsigned int source = 0u; ok && (source < LANGUAGE_SOURCES); source += 1u)
    {
        ok = language_sources_taken(&corpora[source], source, place, sources);
        // The names stay, as the groups hold them. The ranks take the place of the symbols
        for (unsigned int at = 0u; at < corpora[source].text_count; at += 1u)
        {
            platform_cell_released(corpora[source].texts[at].symbols, place);
            corpora[source].texts[at].symbols = EMBED_NULL;
        }
    }
    if (ok)
    {
        language_sources_counted(sources);
    }
    return ok;
}

int language_sources_measured(const LanguageSources *sources, LanguageSourceMaker maker, const void *context,
                              unsigned int width, double *values, double *room)
{
    for (unsigned int at = 0u; at < sources->group_count; at += 1u)
    {
        const LanguageSourceGroup *const group = &sources->groups[at];
        double *const mean = &values[(unsigned long long)at * width];
        unsigned int held = 0u;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = mean, .bytes = (embed_word)width * EMBED_SIZEOF(double), .val = 0u);
        for (unsigned int text = 0u; text < group->count; text += 1u)
        {
            if (maker(&sources->rankings[group->first + text], context, room))
            {
                for (unsigned int value = 0u; value < width; value += 1u)
                {
                    mean[value] += room[value];
                }
                held += 1u;
            }
        }
        if (held == 0u)
        {
            return 0;
        }
        for (unsigned int value = 0u; value < width; value += 1u)
        {
            mean[value] /= (double)held;
        }
    }
    return 1;
}

LanguageSourcesJudged language_sources_judged(const LanguageSources *sources, const double *values, unsigned int width,
                                              unsigned int *nearest)
{
    LanguageSourcesJudged judged = {0};
    const unsigned int count = sources->group_count;
    for (unsigned int one = 0u; one < count; one += 1u)
    {
        const LanguageSourceGroup *const group = &sources->groups[one];
        double least = 0.0;
        nearest[one] = count;
        for (unsigned int other = 0u; other < count; other += 1u)
        {
            const LanguageSourceGroup *const beside = &sources->groups[other];
            const int elsewhere = beside->source != group->source;
            const int same = language_sources_same(group, beside);
            const int paired = (other > one) && group->several && beside->several && (same || !elsewhere);
            if ((other == one) || (!paired && !elsewhere))
            {
                continue;
            }
            const double apart = symbol_web_distance(&values[(unsigned long long)one * width],
                                                     &values[(unsigned long long)other * width], width);
            if (paired)
            {
                judged.same_language += same ? apart : 0.0;
                judged.same_language_pairs += same ? 1u : 0u;
                judged.same_source += same ? 0.0 : apart;
                judged.same_source_pairs += same ? 0u : 1u;
            }
            if (elsewhere && ((nearest[one] == count) || (apart < least)))
            {
                nearest[one] = other;
                least = apart;
            }
        }
        if (group->several)
        {
            judged.total += 1u;
            judged.correct +=
                ((nearest[one] != count) && language_sources_same(group, &sources->groups[nearest[one]])) ? 1u : 0u;
        }
    }
    judged.same_language /= (judged.same_language_pairs != 0u) ? (double)judged.same_language_pairs : 1.0;
    judged.same_source /= (judged.same_source_pairs != 0u) ? (double)judged.same_source_pairs : 1.0;
    return judged;
}
