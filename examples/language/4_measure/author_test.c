// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-001
//
// Does an author have a mark, and at which unit? For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh author_test [corpora]
//
// Several authors have five works each, all English prose of about one period. The language and the script stay still,
// and the century almost does. Only the author changes.
//
// The other results predict that the two units part here. Which character follows which turned out to follow a script.
// It pairs Zulu with Xhosa when they share an alphabet, and it loses Tamil from Malayalam when their scripts diverge.
// These authors share an alphabet whole. That measurement has nothing to work with, and must come out near chance.
//
// The choice of words is the other unit. It gave the author of each paper of the Federalist that was in doubt, from the
// frequencies of small words alone. It is also the unit where a text drifts from its start to its end.
//
// The program measures both on the same texts, and leaves them out one at a time.
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "compute/instrument/word_profile/word_profile.h"

#include "../language_report.h"

#define AUTHOR_PLACE platform_place_g_program_owner
#define AUTHOR_LENGTH 300000u
#define AUTHOR_RANKS 64u
#define AUTHOR_WIDTH (AUTHOR_RANKS * AUTHOR_RANKS)
#define AUTHOR_WORDS 150u
#define AUTHOR_LEAST 4u
#define AUTHOR_ROWS_LEAST 8u
#define AUTHOR_CONFUSED_MOST 4u
// the most characters of the name of a file in a note
#define AUTHOR_NAME 28u

// the texts at 4 bytes a symbol and twice the length, every word of them twice, and a square for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

// a measurement of the works: its name, its rows, and the label that each row finds
typedef struct
{
    const char *label;
    SymbolWebRow *rows;
    unsigned int *found;
    unsigned int row_count;
    unsigned int width;
} AuthorRead;

// the name of the file of a text, cut and with its spaces
static void author_file_put(VerbaLinea *line, const TextCorpusText *text)
{
    char name[TEXT_CORPUS_NAME + 8u];
    char cut[AUTHOR_NAME + 1u];
    VerbaLinea words = mmgr_line_over(name, EMBED_SIZEOF(name));
    mmgr_line_put(&words, text->label);
    mmgr_line_put(&words, ".txt");
    (void)mmgr_line_finish(&words);
    words = mmgr_line_over(cut, EMBED_SIZEOF(cut));
    (void)mmgr_line_put_max(&words, name, AUTHOR_NAME);
    (void)mmgr_line_finish(&words);
    mmgr_line_put(line, "  ");
    language_report_name(line, cut, AUTHOR_NAME);
}

// 1 where a text passes the gate and is long enough, with a note where it does not
static int author_passed(VerbaLinea *line, const TextCorpusText *text)
{
    CorpusGateText gated = {.symbols = text->symbols, .count = text->count, .place = AUTHOR_PLACE};
    if (!corpus_gate_checked(&gated, text->label, 0))
    {
        char name[TEXT_CORPUS_NAME + 8u];
        VerbaLinea words = mmgr_line_over(name, EMBED_SIZEOF(name));
        mmgr_line_put(&words, text->label);
        mmgr_line_put(&words, ".txt");
        (void)mmgr_line_finish(&words);
        author_file_put(line, text);
        mmgr_line_put(line, "errored in the gate: ");
        corpus_gate_note_put(line, name, &gated);
        mmgr_line_ch(line, '\n');
        return 0;
    }
    if (text->count < AUTHOR_LENGTH)
    {
        author_file_put(line, text);
        mmgr_line_put(line, "passed the gate and holds ");
        mmgr_line_decimal(line, text->count, 1u);
        mmgr_line_put(line, " characters, under the ");
        mmgr_line_decimal(line, AUTHOR_LENGTH, 1u);
        mmgr_line_put(line, " needed\n");
        return 0;
    }
    return 1;
}

// the works against each other: one author, two authors, and the works that went to a wrong one
static int author_together_put(VerbaLinea *line, const TextCorpus *corpus, const AuthorRead *read)
{
    double sums[2] = {0.0, 0.0};
    unsigned int pairs[2] = {0u, 0u};
    for (unsigned int one = 0u; one < read->row_count; one += 1u)
    {
        for (unsigned int other = one + 1u; other < read->row_count; other += 1u)
        {
            const unsigned int side = (read->rows[one].label == read->rows[other].label) ? 0u : 1u;
            sums[side] += symbol_web_distance(read->rows[one].values, read->rows[other].values, read->width);
            pairs[side] += 1u;
        }
    }
    if ((pairs[0] != 0u) && (pairs[1] != 0u))
    {
        const double inside = sums[0] / (double)pairs[0];
        const double across = sums[1] / (double)pairs[1];
        mmgr_line_put(line, "\n  ");
        mmgr_line_put(line, read->label);
        mmgr_line_put(line, "\n    two works by one writer     ");
        mmgr_line_fixed(line, inside, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "\n    two works by two writers    ");
        mmgr_line_fixed(line, across, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "\n    a writer holds together: ");
        mmgr_line_put(line, (inside < across) ? "yes\n" : "no\n");
    }
    return language_report_confused(&(LanguageConfusedCfg){.line = line,
                                                           .title = "",
                                                           .corpus = corpus,
                                                           .rows = read->rows,
                                                           .found = read->found,
                                                           .row_count = read->row_count,
                                                           .most = AUTHOR_CONFUSED_MOST,
                                                           .columns = 12u,
                                                           .place = AUTHOR_PLACE}) >= 0;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "author_",
                                           .numbered = 1,
                                           .cap = AUTHOR_LENGTH * 2u,
                                           .place = AUTHOR_PLACE,
                                           .corpus = &corpus}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    // Each cell lasts to the end of the program and grows with the corpus: the persistent tier. One work more keeps a
    // cell of no works from no bytes
    const unsigned long long room = (unsigned long long)corpus.text_count + 1ULL;
    double *const webs = (double *)platform_cell_cleared(room * AUTHOR_WIDTH, EMBED_SIZEOF(double), AUTHOR_PLACE,
                                                         PLATFORM_TIER_PERSISTENT);
    double *const profiles = (double *)platform_cell_cleared(room * AUTHOR_WORDS, EMBED_SIZEOF(double), AUTHOR_PLACE,
                                                             PLATFORM_TIER_PERSISTENT);
    SymbolWebRow *const rows = (SymbolWebRow *)platform_cell_cleared(room * 2ULL, EMBED_SIZEOF(SymbolWebRow),
                                                                     AUTHOR_PLACE, PLATFORM_TIER_PERSISTENT);
    // the labels of both measurements, the words of each work, and the works of each author
    unsigned int *const counts = (unsigned int *)platform_cell_cleared(room * 4ULL, EMBED_SIZEOF(unsigned int),
                                                                       AUTHOR_PLACE, PLATFORM_TIER_PERSISTENT);
    WordProfileText *const works = (WordProfileText *)platform_cell_cleared(
        room, EMBED_SIZEOF(WordProfileText), AUTHOR_PLACE, PLATFORM_TIER_PERSISTENT);
    int ok = (webs != EMBED_NULL) && (profiles != EMBED_NULL) && (rows != EMBED_NULL) && (counts != EMBED_NULL) &&
             (works != EMBED_NULL);
    unsigned int *const words = ok ? &counts[2ULL * room] : EMBED_NULL;
    unsigned int *const by_author = ok ? &counts[3ULL * room] : EMBED_NULL;
    unsigned int kept = 0u;
    unsigned int authors = 0u;
    for (unsigned int at = 0u; ok && (at < corpus.text_count); at += 1u)
    {
        const TextCorpusText *const text = &corpus.texts[at];
        if (!author_passed(line, text))
        {
            continue;
        }
        double *const web = &webs[(unsigned long long)kept * AUTHOR_WIDTH];
        ok = language_report_web(text->symbols, AUTHOR_LENGTH, AUTHOR_RANKS, AUTHOR_PLACE, web) == LANGUAGE_WEB_MADE;
        rows[kept] = (SymbolWebRow){.values = web, .label = text->language};
        works[kept] = (WordProfileText){.symbols = text->symbols, .count = AUTHOR_LENGTH};
        authors += (by_author[text->language] == 0u) ? 1u : 0u;
        by_author[text->language] += 1u;
        kept += 1u;
    }
    if (ok && (authors < AUTHOR_LEAST))
    {
        mmgr_line_put(line, "  only ");
        mmgr_line_decimal(line, authors, 1u);
        mmgr_line_put(line, " writers loaded\n");
        return 0;
    }
    ok = ok && word_profile_made(&(WordProfileCfg){.texts = works,
                                                   .text_count = kept,
                                                   .vocabulary = AUTHOR_WORDS,
                                                   .profiles = profiles,
                                                   .words = words,
                                                   .place = AUTHOR_PLACE});
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    unsigned int profiled = 0u;
    for (unsigned int at = 0u; at < kept; at += 1u)
    {
        if (words[at] >= WORD_PROFILE_WORDS_LEAST)
        {
            rows[room + profiled] = (SymbolWebRow){.values = &profiles[(unsigned long long)at * AUTHOR_WORDS],
                                                   .label = rows[at].label};
            profiled += 1u;
        }
    }
    const AuthorRead reads[2] = {
        {"which character follows which", rows, counts, kept, AUTHOR_WIDTH},
        {"how often each common word", &rows[room], &counts[room], profiled, AUTHOR_WORDS}};
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, kept, 1u);
    mmgr_line_put(line, " works by ");
    mmgr_line_decimal(line, authors, 1u);
    mmgr_line_put(line, " writers, each cut to ");
    mmgr_line_decimal(line, AUTHOR_LENGTH, 1u);
    mmgr_line_put(line, " characters. Guessing gets ");
    mmgr_line_fixed(line, 100.0 / (double)authors, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " percent\n\n");
    for (unsigned int author = 0u; author < corpus.language_count; author += 1u)
    {
        if (by_author[author] != 0u)
        {
            mmgr_line_put(line, "  ");
            language_report_name(line, corpus.languages[author].name, 14u);
            mmgr_line_decimal(line, by_author[author], 1u);
            mmgr_line_put(line, " works\n");
        }
    }
    mmgr_line_put(line, "\n  ");
    language_report_name(line, "reading", 30u);
    language_report_name(line, "correct", 14u);
    mmgr_line_put(line, "share\n");
    for (unsigned int read = 0u; ok && (read < 2u); read += 1u)
    {
        const AuthorRead *const one = &reads[read];
        if (one->row_count < AUTHOR_ROWS_LEAST)
        {
            continue;
        }
        ok = symbol_web_leave_one_out(&(SymbolWebLeaveCfg){.rows = one->rows,
                                                           .row_count = one->row_count,
                                                           .label_count = corpus.language_count,
                                                           .width = one->width,
                                                           .found = one->found,
                                                           .place = AUTHOR_PLACE});
        unsigned int correct = 0u;
        for (unsigned int row = 0u; ok && (row < one->row_count); row += 1u)
        {
            correct += (one->found[row] == one->rows[row].label) ? 1u : 0u;
        }
        mmgr_line_put(line, "  ");
        language_report_name(line, one->label, 30u);
        language_report_share(line, correct, one->row_count, 14u);
    }
    for (unsigned int read = 0u; ok && (read < 2u); read += 1u)
    {
        ok = (reads[read].row_count < AUTHOR_ROWS_LEAST) || author_together_put(line, &corpus, &reads[read]);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    return 0;
}
