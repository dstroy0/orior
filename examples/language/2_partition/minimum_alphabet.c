// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-2-002
//
// How few symbols does a relation of languages survive on? For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh minimum_alphabet [corpora]
//
// The letters c, x and q out of every language changed the closest pair by 0.0002. The measurement does not rest on
// any one character. That asks the opposite question: how much of a script can go before a relation is out of sight.
//
// The program cuts the alphabet down. It keeps the few most common symbols of each text and folds every other one into
// one symbol. That deletes nothing. The places stay, the text keeps its length, and only the count of the distinctions
// falls. The sweep goes from thirty two to two, where two is whether a character is the most common one.
//
// What each step shows is not the distance, but whether it still separates. Two pairs are close and two are not. The
// level where a close pair is no longer the closer one is where the relation stops. Distances shrink with the symbols
// for reasons of arithmetic. The numbers alone say nothing, and their order says everything.
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"

#include "../language_report.h"

#define MINIMUM_PLACE platform_place_g_program_owner
#define MINIMUM_LENGTH 500000u
#define MINIMUM_LEVELS 9u
#define MINIMUM_TEXTS 8u
#define MINIMUM_LEAST 6u
#define MINIMUM_PAIRS 4u
// the ranks of the widest square
#define MINIMUM_RANKS 32u
#define MINIMUM_WIDTH (MINIMUM_RANKS * MINIMUM_RANKS)

static const unsigned int s_levels[MINIMUM_LEVELS] = {32u, 24u, 16u, 12u, 8u, 6u, 4u, 3u, 2u};

typedef struct
{
    const char *name;
    const char *file;
} MinimumText;

static const MinimumText s_texts[MINIMUM_TEXTS] = {
    {"zulu", "afr_zulu"},         {"xhosa", "afr_xhosa"},     {"shona", "afr_shona"},   {"somali", "afr_somali"},
    {"spanish", "para_spanish"}, {"french", "para_french"}, {"german", "para_german"}, {"finnish", "para_finnish"},
};

// Each close pair and then the far pair that it must stay under, in the columns of the report
static const char *const s_pairs[MINIMUM_PAIRS][2] = {
    {"zulu", "xhosa"}, {"zulu", "somali"}, {"spanish", "french"}, {"spanish", "finnish"}};

// a text by the ranks of its symbols, and its square at one level
typedef struct
{
    const char *name;
    SymbolRanking ranking;
    double web[MINIMUM_WIDTH];
} MinimumHeld;

// one text at 4 bytes a symbol and twice the length, the ranks of every text, and a coarse copy of one
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// every text that is there and holds half the length, ranked. The count of them, or MINIMUM_TEXTS + 1 with no room
static unsigned int minimum_read(const char *folder, MinimumHeld *held)
{
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < MINIMUM_TEXTS; at += 1u)
    {
        char path[TEXT_CORPUS_PATH];
        CorpusGateText text;
        if (!language_report_path(path, TEXT_CORPUS_PATH, folder, "", s_texts[at].file) ||
            !corpus_gate_read(&(CorpusGateCfg){
                .path = path, .cap = MINIMUM_LENGTH * 2u, .place = MINIMUM_PLACE, .text = &text}))
        {
            continue;
        }
        int ok = 1;
        if (text.count >= (MINIMUM_LENGTH / 2u))
        {
            held[kept].name = s_texts[at].name;
            ok = symbol_ranking_made(
                &(SymbolRankingCfg){.symbols = text.symbols,
                                    .count = (text.count < MINIMUM_LENGTH) ? text.count : MINIMUM_LENGTH,
                                    .place = MINIMUM_PLACE,
                                    .ranking = &held[kept].ranking});
            kept += 1u;
        }
        corpus_gate_released(&text);
        if (!ok)
        {
            return MINIMUM_TEXTS + 1u;
        }
    }
    return kept;
}

// The square of a text with `level` symbols: its first ranks, and one symbol for all the others. That symbol can be the
// most common one, and so the coarse text takes ranks of its own
static int minimum_coarse(MinimumHeld *held, unsigned int level, unsigned int *coarse)
{
    for (unsigned int at = 0u; at < held->ranking.count; at += 1u)
    {
        const unsigned int rank = held->ranking.ranks[at];
        coarse[at] = (rank < (level - 1u)) ? rank : level;
    }
    return language_report_web(coarse, held->ranking.count, level, MINIMUM_PLACE, held->web);
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    // Both cells last to the end of the program, past the cells of each text: the persistent tier
    MinimumHeld *const held = (MinimumHeld *)platform_cell_cleared(MINIMUM_TEXTS, EMBED_SIZEOF(MinimumHeld),
                                                                   MINIMUM_PLACE, PLATFORM_TIER_PERSISTENT);
    unsigned int *const coarse = (unsigned int *)platform_cell_cleared(MINIMUM_LENGTH, EMBED_SIZEOF(unsigned int),
                                                                       MINIMUM_PLACE, PLATFORM_TIER_PERSISTENT);
    const unsigned int count =
        ((held != EMBED_NULL) && (coarse != EMBED_NULL)) ? minimum_read(folder, held) : (MINIMUM_TEXTS + 1u);
    int ok = count <= MINIMUM_TEXTS;
    if (ok && (count < MINIMUM_LEAST))
    {
        mmgr_line_put(line, "  only ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, " languages loaded\n");
        return 0;
    }
    LanguageFamilyRow rows[MINIMUM_TEXTS];
    for (unsigned int at = 0u; ok && (at < count); at += 1u)
    {
        rows[at] = (LanguageFamilyRow){.name = held[at].name, .values = held[at].web};
    }
    mmgr_line_put(line, "  distances shrink as symbols are folded together. Is the close pair still\n"
                        "  closer than the far pair at each level?\n\n  ");
    language_report_name(line, "symbols", 8u);
    language_report_name(line, "zulu, xhosa", 15u);
    language_report_name(line, "zulu, somali", 15u);
    language_report_name(line, "spanish, french", 15u);
    language_report_name(line, "spanish, finnish", 15u);
    mmgr_line_put(line, "both still hold\n");
    for (unsigned int level = 0u; ok && (level < MINIMUM_LEVELS); level += 1u)
    {
        const LanguageFamilyCfg field = {
            .rows = rows, .row_count = count, .width = s_levels[level] * s_levels[level]};
        for (unsigned int at = 0u; ok && (at < count); at += 1u)
        {
            ok = minimum_coarse(&held[at], s_levels[level], coarse) == LANGUAGE_WEB_MADE;
        }
        double marks[MINIMUM_PAIRS];
        int there = ok;
        for (unsigned int pair = 0u; there && (pair < MINIMUM_PAIRS); pair += 1u)
        {
            const unsigned int one = language_report_row(&field, s_pairs[pair][0]);
            const unsigned int other = language_report_row(&field, s_pairs[pair][1]);
            there = (one < count) && (other < count);
            marks[pair] = there ? language_report_apart(&field, one, other) : 0.0;
        }
        if (!there)
        {
            continue;
        }
        mmgr_line_put(line, "  ");
        language_report_count(line, s_levels[level], 8u);
        for (unsigned int pair = 0u; pair < MINIMUM_PAIRS; pair += 1u)
        {
            language_report_number(line, marks[pair], 5u, 15u);
            mmgr_line_ch(line, ' ');
        }
        mmgr_line_put(line, ((marks[0] < marks[1]) && (marks[2] < marks[3])) ? "yes\n" : "no\n");
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    mmgr_line_put(line, "\n  the lowest level where both still hold is the fewest symbols a relationship\n"
                        "  of this type survives on\n");
    return 0;
}
