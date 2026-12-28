// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-007
//
// The family again with the English that no one translated taken out, for Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh clean_dravidian [corpora]
//
// Four explanations came up for a family that turned over. An alignment of the scripts moved nothing. Whole clusters
// for a unit made it worse. The stop rows at the distinctions of Tamil made it worse again. The fourth is the files.
//
// They hold English in uneven amounts. Telugu is 30.0 percent Latin characters and only 47.8 percent Telugu. Hindi is
// 14.8 percent Latin, Tamil 2.1 and Marathi 1.8. The texts are subtitles of videos for schools, and each translator
// left some of them as they were. The nearest neighbor of Telugu was Bengali, as a third of its file is not Telugu.
//
// This program cuts each file to its own script and asks the same three questions. What stays is the family or it is
// not, and the answer is about the languages.
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "compute/instrument/unicode_class/unicode_class.h"

#include "../language_report.h"

#define CLEAN_PLACE platform_place_g_program_owner
#define CLEAN_READ 3000000u
#define CLEAN_LENGTH 300000u
#define CLEAN_RANKS 64u
#define CLEAN_WIDTH (CLEAN_RANKS * CLEAN_RANKS)
#define CLEAN_LEAST 5u
#define CLEAN_LANGUAGES 7u

typedef struct
{
    const char *name;
    UnicodeScript script;
} CleanLanguage;

// in the order of the names
static const CleanLanguage s_languages[CLEAN_LANGUAGES] = {
    {"bengali", UNICODE_SCRIPT_BENGALI},     {"hindi", UNICODE_SCRIPT_DEVANAGARI},
    {"kannada", UNICODE_SCRIPT_KANNADA},     {"malayalam", UNICODE_SCRIPT_MALAYALAM},
    {"marathi", UNICODE_SCRIPT_DEVANAGARI},  {"tamil", UNICODE_SCRIPT_TAMIL},
    {"telugu", UNICODE_SCRIPT_TELUGU},
};

// one text at 4 bytes a symbol, its ranks, and two squares for each language
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// Every symbol outside `script` out of the text, in place, and every run of spaces made one. A symbol that goes leaves
// no space. The count of the symbols that stay
static unsigned int clean_own(unsigned int *symbols, unsigned int count, UnicodeScript script)
{
    unsigned int kept = 0u;
    int broken = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int symbol = symbols[at];
        if (unicode_space(symbol))
        {
            broken = 1;
            continue;
        }
        if (unicode_class(symbol).script != script)
        {
            continue;
        }
        if (broken && (kept != 0u))
        {
            symbols[kept] = ' ';
            kept += 1u;
        }
        broken = 0;
        symbols[kept] = symbol;
        kept += 1u;
    }
    return kept;
}

// The square of the first symbols of a text and the count of its distinct ones. 1, or 0 where the pool has no room
static int clean_web(const unsigned int *symbols, double *web, unsigned int *distinct)
{
    SymbolRanking ranking;
    if (!symbol_ranking_made(&(SymbolRankingCfg){
            .symbols = symbols, .count = CLEAN_LENGTH, .place = CLEAN_PLACE, .ranking = &ranking}))
    {
        return 0;
    }
    const int made = symbol_web(&ranking, CLEAN_RANKS, web);
    *distinct = ranking.distinct;
    symbol_ranking_released(&ranking);
    return made;
}

// Both squares of a language: 1 where it is long enough, 0 where it is not or is not there, or -1 where the pool has no
// room
static int clean_language(VerbaLinea *line, const char *folder, const CleanLanguage *language, double *webs,
                          unsigned int *distinct)
{
    char path[TEXT_CORPUS_PATH];
    unsigned long long size = 0ULL;
    unsigned int *symbols = EMBED_NULL;
    unsigned int count = 0u;
    if (!language_report_path(path, TEXT_CORPUS_PATH, folder, "drav_", language->name) ||
        !platform_file_size(path, &size))
    {
        return 0;
    }
    if (!text_corpus_file(&(TextCorpusFileCfg){
            .path = path, .cap = CLEAN_READ, .place = CLEAN_PLACE, .symbols = &symbols, .count = &count}))
    {
        return -1;
    }
    // the cut writes over the text, and so the square of the whole text comes first
    int made = (count >= CLEAN_LENGTH) ? (clean_web(symbols, webs, distinct) ? 1 : -1) : 0;
    const unsigned int kept = clean_own(symbols, count, language->script);
    if (kept < CLEAN_LENGTH)
    {
        made = (made < 0) ? made : 0;
    }
    if (made == 0)
    {
        mmgr_line_put(line, "  ");
        language_report_name(line, language->name, 12u);
        mmgr_line_put(line, "holds ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, " characters, ");
        mmgr_line_decimal(line, kept, 1u);
        mmgr_line_put(line, " of its own, and is left out\n");
    }
    made = ((made == 1) && !clean_web(symbols, &webs[CLEAN_WIDTH], &distinct[1])) ? -1 : made;
    platform_cell_released(symbols, CLEAN_PLACE);
    return made;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    // The squares last to the end of the program, past the cells of each text: the persistent tier
    double *const values = (double *)platform_cell_cleared(2ULL * CLEAN_LANGUAGES * CLEAN_WIDTH, EMBED_SIZEOF(double),
                                                           CLEAN_PLACE, PLATFORM_TIER_PERSISTENT);
    LanguageFamilyRow dirty[CLEAN_LANGUAGES];
    LanguageFamilyRow clean[CLEAN_LANGUAGES];
    unsigned int distinct[CLEAN_LANGUAGES][2];
    unsigned int kept = 0u;
    int ok = values != EMBED_NULL;
    for (unsigned int at = 0u; ok && (at < CLEAN_LANGUAGES); at += 1u)
    {
        double *const webs = &values[2ULL * kept * CLEAN_WIDTH];
        const int made = clean_language(line, folder, &s_languages[at], webs, distinct[kept]);
        ok = made >= 0;
        if (made == 1)
        {
            dirty[kept] = (LanguageFamilyRow){.name = s_languages[at].name, .values = webs};
            clean[kept] = (LanguageFamilyRow){.name = s_languages[at].name, .values = &webs[CLEAN_WIDTH]};
            kept += 1u;
        }
    }
    if (!ok)
    {
        mmgr_line_put(line, "  a text did not read, or the pool cannot hold the measurement\n");
        return 1;
    }
    if (kept < CLEAN_LEAST)
    {
        mmgr_line_put(line, "  too few languages loaded\n");
        return 0;
    }
    mmgr_line_put(line, "  distinct symbols in ");
    mmgr_line_decimal(line, CLEAN_LENGTH, 1u);
    mmgr_line_put(line, " characters, before and after\n  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, "as fetched", 14u);
    mmgr_line_put(line, "own script only\n");
    for (unsigned int at = 0u; at < kept; at += 1u)
    {
        mmgr_line_put(line, "  ");
        language_report_name(line, clean[at].name, 12u);
        language_report_count(line, distinct[at][0], 14u);
        mmgr_line_decimal(line, distinct[at][1], 1u);
        mmgr_line_ch(line, '\n');
    }
    const LanguageFamilyCfg dirty_field = {.rows = dirty, .row_count = kept, .width = CLEAN_WIDTH};
    const LanguageFamilyCfg clean_field = {.rows = clean, .row_count = kept, .width = CLEAN_WIDTH};
    mmgr_line_ch(line, '\n');
    language_report_distances(line, &clean_field);
    language_report_dravidian(line, &dirty_field, "as fetched, English and all");
    language_report_dravidian(line, &clean_field, "cut to its own script");
    return 0;
}
