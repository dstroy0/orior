// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-013
//
// Is the square ever the best description of a text? For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh descriptor_bakeoff [corpora]
//
// Which character follows which is 4,096 numbers, and every result on language in this work came from it. Two far
// smaller descriptions met it or beat it. The lengths of words in 21 shares gave the same families. A ratio of scripts
// in three numbers found Japanese authors nearly five times as often. Is there a question here that the square wins?
//
// Six descriptions of the same texts meet four questions. The most important one is how often each character comes,
// with nothing about what follows what. It is the square with no structure. If it does as well as the square, the pairs
// of the square are worth nothing. Every result here then rests on the frequencies.
//
// Each question has one score. A text goes to the group with the nearest mean of the others, and the score counts the
// ones that find their own group. The report gives the rate of a guess for each question. A score then has a sense
// with no count of the groups.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/word_length/word_length.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#include "../german_texts.h"
#include "../language_report.h"

#include "base/arith/arith.h"

#define BAKEOFF_PLACE platform_place_g_program_owner
#define BAKEOFF_RANKS 64u
#define BAKEOFF_COARSE_RANKS 16u
// The fewest words for a spread of lengths. The Japanese texts have 30,000 characters, and a floor of 5,000 words would
// drop the one question that this program asks two times
#define BAKEOFF_WORDS_LEAST 2000u
#define BAKEOFF_TEXTS_LEAST 8u
#define BAKEOFF_DESCRIPTIONS 6u
#define BAKEOFF_FOLDERS 3u
#define BAKEOFF_GERMAN_TEXTS 45u

// a description: its name, the count of its numbers, and the place of the first one in the numbers of a text
typedef struct
{
    const char *label;
    unsigned int width;
    unsigned int first;
} BakeoffDescription;

static const BakeoffDescription s_descriptions[BAKEOFF_DESCRIPTIONS] = {
    {"which character follows which", 4096u, 0u},
    {"the same, coarser", 256u, 4096u},
    {"how often each character is used", BAKEOFF_RANKS, 4352u},
    {"how the word lengths are spread", WORD_LENGTH_SHARES, 4416u},
    {"word length, mean and spread", 2u, 4437u},
    {"alphabet size and commonest share", 2u, 4439u}};

// the numbers of every description of one text
#define BAKEOFF_WIDTH 4441u

// A question over the texts of a folder: the prefix of the files, and the characters that a text gives. The group of a
// text is the family of its language where `cuts` is 0. Else it is the name less that many of its last parts
typedef struct
{
    const char *title;
    const char *prefix;
    unsigned int length;
    unsigned int cuts;
} BakeoffQuestion;

static const BakeoffQuestion s_questions[BAKEOFF_FOLDERS] = {{"which family a language is in", "para_", 300000u, 0u},
                                                             {"which writer wrote it, english", "author_", 200000u, 1u},
                                                             {"which writer wrote it, japanese", "jp_", 30000u, 2u}};

// a text: its group, its numbers, and 1 for each description that it has
typedef struct
{
    TextCorpusLanguage group;
    unsigned int label;
    double *values;
    int has[BAKEOFF_DESCRIPTIONS];
} BakeoffRow;

// The rows of one question. The two cells are the largest that a question needs
typedef struct
{
    BakeoffRow *rows;
    unsigned int count;
    unsigned int groups;
    double *values;
} BakeoffTexts;

// the texts of one question at 4 bytes a symbol, their numbers, and the bytes of an archive's member
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// Every description of one text into its row. 1, or 0 where the pool cannot meet the ranks
static int bakeoff_described(const unsigned int *symbols, unsigned int count, BakeoffRow *row)
{
    SymbolRanking ranking;
    WordLength lengths;
    if (!symbol_ranking_made(
            &(SymbolRankingCfg){.symbols = symbols, .count = count, .place = BAKEOFF_PLACE, .ranking = &ranking}))
    {
        return 0;
    }
    row->has[0] = symbol_web(&ranking, BAKEOFF_RANKS, &row->values[s_descriptions[0].first]);
    row->has[1] = symbol_web(&ranking, BAKEOFF_COARSE_RANKS, &row->values[s_descriptions[1].first]);
    row->has[2] = symbol_web_marginal(&ranking, BAKEOFF_RANKS, &row->values[s_descriptions[2].first]);
    row->has[3] = word_length_read(symbols, count, BAKEOFF_WORDS_LEAST, &lengths);
    row->has[4] = row->has[3];
    row->has[5] = ranking.distinct >= 2u;
    if (row->has[3])
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &row->values[s_descriptions[3].first], .src = lengths.shares,
                   .bytes = EMBED_SIZEOF(lengths.shares));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &row->values[s_descriptions[4].first],
                   .src = lengths.mean_and_deviation, .bytes = EMBED_SIZEOF(lengths.mean_and_deviation));
    }
    // how many symbols the text uses in effect, and the share of the most common one
    double squares = 0.0;
    for (unsigned int rank = 0u; rank < ranking.distinct; rank += 1u)
    {
        const double share = (double)ranking.counts[rank] / (double)count;
        squares += share * share;
    }
    row->values[s_descriptions[5].first] = 1.0 / squares;
    row->values[s_descriptions[5].first + 1u] = (double)ranking.counts[0] / (double)count;
    symbol_ranking_released(&ranking);
    return 1;
}

// the group that the name of a text gives, or 0 where its language has no family
static int bakeoff_group(const char *stem, unsigned int cuts, TextCorpusLanguage *group)
{
    const char *const family = (cuts == 0u) ? language_family_of(stem, LANGUAGE_FAMILY_EVERY) : stem;
    if (family == EMBED_NULL)
    {
        return 0;
    }
    embed_word bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = family, .cap = TEXT_CORPUS_NAME - 1u);
    *group = (TextCorpusLanguage){{0}};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = group->name, .src = family, .bytes = bytes);
    for (unsigned int cut = 0u; cut < cuts; cut += 1u)
    {
        char *const last = (char *)EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = group->name,
                                              .cap = TEXT_CORPUS_NAME, .byte = '_');
        if (last != EMBED_NULL)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = last,
                       .bytes = (embed_word)TEXT_CORPUS_NAME - (embed_word)(last - group->name), .val = 0u);
        }
    }
    return 1;
}

// the label of the row's group: that of an earlier row of it, or the next one
static void bakeoff_labelled(BakeoffTexts *texts, BakeoffRow *row)
{
    row->label = texts->groups;
    for (unsigned int at = 0u; (row->label == texts->groups) && (at < texts->count); at += 1u)
    {
        const int same = EMBED_CALL(memor.cmp, MemoriaCfg, .src = texts->rows[at].group.name, .other = row->group.name,
                                    .bytes = TEXT_CORPUS_NAME) == 0;
        row->label = same ? texts->rows[at].label : row->label;
    }
    texts->groups += (row->label == texts->groups) ? 1u : 0u;
}

// the two cells for `count` texts, which bakeoff_released gives back
static int bakeoff_begun(BakeoffTexts *texts, unsigned int count)
{
    // Both cells last as long as the question, past this call: the persistent tier
    *texts =
        (BakeoffTexts){.rows = (BakeoffRow *)platform_cell_cleared(count + 1ULL, EMBED_SIZEOF(BakeoffRow),
                                                                   BAKEOFF_PLACE, PLATFORM_TIER_PERSISTENT),
                       .values = (double *)platform_cell_cleared((count + 1ULL) * BAKEOFF_WIDTH, EMBED_SIZEOF(double),
                                                                 BAKEOFF_PLACE, PLATFORM_TIER_PERSISTENT)};
    return (texts->rows != EMBED_NULL) && (texts->values != EMBED_NULL);
}

static void bakeoff_released(BakeoffTexts *texts)
{
    platform_cell_released(texts->values, BAKEOFF_PLACE);
    platform_cell_released(texts->rows, BAKEOFF_PLACE);
}

// The text into the next row. 1, or 0 where the pool cannot meet a cell
static int bakeoff_text_taken(BakeoffTexts *texts, const TextCorpusLanguage *group, const unsigned int *symbols,
                              unsigned int count)
{
    BakeoffRow *const row = &texts->rows[texts->count];
    row->group = *group;
    row->values = &texts->values[(unsigned long long)texts->count * BAKEOFF_WIDTH];
    bakeoff_labelled(texts, row);
    texts->count += 1u;
    return bakeoff_described(symbols, count, row);
}

// The texts of a folder question. 1, or 0 where the folder does not read or the pool cannot meet a cell
static int bakeoff_folder_read(const char *folder, const BakeoffQuestion *question, BakeoffTexts *texts)
{
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = question->prefix,
                                           .cap = question->length * 2u,
                                           .least = question->length,
                                           .place = BAKEOFF_PLACE,
                                           .corpus = &corpus}))
    {
        return 0;
    }
    int ok = bakeoff_begun(texts, corpus.text_count);
    for (unsigned int at = 0u; ok && (at < corpus.text_count); at += 1u)
    {
        const TextCorpusText *const text = &corpus.texts[at];
        CorpusGateText gated = {.symbols = text->symbols, .count = text->count, .place = BAKEOFF_PLACE};
        TextCorpusLanguage group;
        if (corpus_gate_checked(&gated, text->label, 1) && (gated.count >= question->length) &&
            bakeoff_group(corpus.languages[text->language].name, question->cuts, &group))
        {
            ok = bakeoff_text_taken(texts, &group, gated.symbols, question->length);
        }
    }
    text_corpus_released(&corpus);
    return ok;
}

// the first texts of each century of the German archive, by their names
static int bakeoff_german_read(const char *folder, BakeoffTexts *texts)
{
    GermanText held[BAKEOFF_GERMAN_TEXTS];
    // the cell goes back at the end of this call: the temporary tier
    unsigned int *const symbols = (unsigned int *)platform_cell_taken((unsigned long long)BAKEOFF_GERMAN_TEXTS *
                                                                          GERMAN_LENGTH * EMBED_SIZEOF(unsigned int),
                                                                      BAKEOFF_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = bakeoff_begun(texts, BAKEOFF_GERMAN_TEXTS * GERMAN_CENTURIES) && (symbols != EMBED_NULL);
    for (unsigned int century = 0u; ok && (century < GERMAN_CENTURIES); century += 1u)
    {
        const int read = german_texts_read(&(GermanTextsCfg){.folder = folder,
                                                             .century = century,
                                                             .most = BAKEOFF_GERMAN_TEXTS,
                                                             .place = BAKEOFF_PLACE,
                                                             .texts = held,
                                                             .symbols = symbols});
        TextCorpusLanguage group = {{0}};
        VerbaLinea name = mmgr_line_over(group.name, TEXT_CORPUS_NAME);
        mmgr_line_put(&name, german_century(century));
        (void)mmgr_line_finish(&name);
        ok = read >= 0;
        for (int at = 0; ok && (at < read); at += 1)
        {
            ok = bakeoff_text_taken(texts, &group, &symbols[(unsigned long long)at * GERMAN_LENGTH], GERMAN_LENGTH);
        }
    }
    platform_cell_released(symbols, BAKEOFF_PLACE);
    return ok;
}

// Each text against the groups of the others, by one description. The share in percent into `share`, below 0 where no
// group has two texts. 1, or 0 where the pool cannot meet a cell
static int bakeoff_scored_put(VerbaLinea *line, const BakeoffTexts *texts, unsigned int description, double *share)
{
    const BakeoffDescription *const one = &s_descriptions[description];
    // the two cells go back at the end of this call: the temporary tier
    SymbolWebRow *const rows = (SymbolWebRow *)platform_cell_cleared(texts->count, EMBED_SIZEOF(SymbolWebRow),
                                                                     BAKEOFF_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned int *const counts = (unsigned int *)platform_cell_cleared(2ULL * texts->count, EMBED_SIZEOF(unsigned int),
                                                                       BAKEOFF_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = (rows != EMBED_NULL) && (counts != EMBED_NULL);
    unsigned int *const found = ok ? &counts[texts->count] : EMBED_NULL;
    unsigned int kept = 0u;
    *share = -1.0;
    for (unsigned int at = 0u; ok && (at < texts->count); at += 1u)
    {
        if (texts->rows[at].has[description])
        {
            rows[kept] = (SymbolWebRow){.values = &texts->rows[at].values[one->first], .label = texts->rows[at].label};
            counts[texts->rows[at].label] += 1u;
            kept += 1u;
        }
    }
    const int enough = kept >= BAKEOFF_TEXTS_LEAST;
    ok = ok && (!enough || symbol_web_leave_one_out(&(SymbolWebLeaveCfg){.rows = rows,
                                                                         .row_count = kept,
                                                                         .label_count = texts->groups,
                                                                         .width = one->width,
                                                                         .found = found,
                                                                         .place = BAKEOFF_PLACE}));
    unsigned int right = 0u;
    unsigned int scored = 0u;
    for (unsigned int at = 0u; ok && enough && (at < kept); at += 1u)
    {
        const int several = counts[rows[at].label] >= 2u;
        scored += several ? 1u : 0u;
        right += (several && (found[at] == rows[at].label)) ? 1u : 0u;
    }
    if (ok && (!enough || (scored != 0u)))
    {
        mmgr_line_put(line, "    ");
        language_report_name(line, one->label, 36u);
        language_report_count(line, one->width, 9u);
        if (enough)
        {
            language_report_share(line, right, scored, 13u);
            *share = (100.0 * (double)right) / (double)scored;
        }
        else
        {
            mmgr_line_put(line, "cannot be measured here\n");
        }
    }
    platform_cell_released(counts, BAKEOFF_PLACE);
    platform_cell_released(rows, BAKEOFF_PLACE);
    return ok;
}

// every description against one question. 1, or 0 where the pool cannot meet a cell
static int bakeoff_question_put(VerbaLinea *line, const char *title, const BakeoffTexts *texts)
{
    unsigned int best = BAKEOFF_DESCRIPTIONS;
    double best_share = -1.0;
    mmgr_line_put(line, "  ");
    mmgr_line_put(line, title);
    if (texts->count < BAKEOFF_TEXTS_LEAST)
    {
        mmgr_line_put(line, ": too few texts\n\n");
        return 1;
    }
    mmgr_line_put(line, ", ");
    mmgr_line_decimal(line, texts->count, 1u);
    mmgr_line_put(line, " texts\n    ");
    language_report_name(line, "description", 36u);
    language_report_name(line, "numbers", 9u);
    language_report_name(line, "found", 13u);
    mmgr_line_put(line, "share\n");
    int ok = 1;
    for (unsigned int at = 0u; ok && (at < BAKEOFF_DESCRIPTIONS); at += 1u)
    {
        double share = -1.0;
        ok = bakeoff_scored_put(line, texts, at, &share);
        best = (share > best_share) ? at : best;
        best_share = arith_max(share, best_share);
    }
    if (ok && (best != BAKEOFF_DESCRIPTIONS))
    {
        mmgr_line_put(line, "    guessing gets ");
        mmgr_line_fixed(line, 100.0 / (double)texts->groups, 1u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " percent, and the best here is ");
        mmgr_line_put(line, s_descriptions[best].label);
        mmgr_line_put(line, " at ");
        mmgr_line_decimal(line, s_descriptions[best].width, 1u);
        mmgr_line_put(line, " numbers\n\n");
    }
    return ok;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    int ok = 1;
    for (unsigned int at = 0u; ok && (at <= BAKEOFF_FOLDERS); at += 1u)
    {
        const int german = at == BAKEOFF_FOLDERS;
        BakeoffTexts texts = {0};
        ok = german ? bakeoff_german_read(folder, &texts) : bakeoff_folder_read(folder, &s_questions[at], &texts);
        ok = ok &&
             bakeoff_question_put(line, german ? "which century it is from, german" : s_questions[at].title, &texts);
        bakeoff_released(&texts);
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the corpora did not read, or the pool cannot hold the measurement\n");
        return 1;
    }
    return 0;
}
