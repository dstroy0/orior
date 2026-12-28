// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-004
//
// The grammar in a capital letter, apart from the arithmetic of a split vocabulary. For Section 4.13 of
// theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh case_or_splitting [corpora]
//
// Words with their case have fewer readings each, in every language. That looks like languages that use capitals for
// grammar, and it does not show it. Two keys for a word in place of one divide its readings, whatever divides them. The
// count then falls for reasons of arithmetic.
//
// The null here removes the arithmetic. Every word that case splits keeps the same two keys, with the same number of
// words in each. The words then go to them at random, and not by how the text has them. The vocabulary keeps its size
// and its frequencies, and loses only the tie of the capital to the reading. A drop that stays against this null is
// the language that marks something. A drop that is no larger was the split alone.
//
// The first word of a sentence goes to lower case. German marks a noun inside a sentence, and every language puts a
// capital on the first word whether it is a noun or not. Without case everywhere, the grammar goes too. With case
// everywhere, a form of the first place has a key of its own and too few contexts. The counts start at the second word,
// as the key of the first is in lower case by construction.
//
// A treebank records the reading of a word where the word stood, and not every one that it can have. Each language
// stands against its own null alone, which that limit does not reach.
#include "../../0_experimental/exact_zeta/zeta_shuffle.h"
#include "base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"

#include "../language_report.h"
#include "../treebank_report.h"

#define CASE_PLACE platform_place_g_program_owner
#define CASE_DRAWS 5u
#define CASE_SEED 0x4A21u
// the table that cluster_branch.c reads, and the most bytes of it
#define CASE_TABLE "build/case_branch.csv"
#define CASE_TABLE_BYTES 8192u

// a language: its words, its keys with no case and with it, the mean readings of a word with each, and the null
typedef struct
{
    unsigned int language;
    unsigned int words;
    unsigned int folded_keys;
    unsigned int written_keys;
    double folded;
    double written;
    double null;
    double scatter;
} CaseRow;

// the numbers of one treebank, its texts and their sort
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// the drop past the null, the largest first
static int case_order(const void *left, const void *right)
{
    const CaseRow *const one = (const CaseRow *)left;
    const CaseRow *const other = (const CaseRow *)right;
    const double first = one->written - one->null;
    const double second = other->written - other->null;
    return (first == second) ? 0 : ((first < second) ? -1 : 1);
}

// The mean count of readings over the words past the first of each sentence, with `keys` for the words. The count of
// the keys goes into `used`. It is negative where the pool cannot meet a cell. `room` has a place for each form
static double case_readings(const Treebank *treebank, const unsigned int *keys, unsigned int *room, unsigned int *used)
{
    if (!treebank_distinct(&(TreebankDistinctCfg){.keys = keys,
                                                  .values = treebank->readings,
                                                  .count = treebank->word_count,
                                                  .key_count = treebank->form_count,
                                                  .distinct = room,
                                                  .place = CASE_PLACE}))
    {
        return -1.0;
    }
    unsigned long long sum = 0ULL;
    unsigned int marks = 0u;
    for (unsigned int sentence = 0u; sentence < treebank->sentence_count; sentence += 1u)
    {
        for (unsigned int word = treebank->starts[sentence] + 1u; word < treebank->starts[sentence + 1u]; word += 1u)
        {
            sum += room[keys[word]];
            marks += 1u;
        }
    }
    *used = 0u;
    for (unsigned int form = 0u; form < treebank->form_count; form += 1u)
    {
        *used += (room[form] != 0u) ? 1u : 0u;
    }
    return (double)sum / (double)marks;
}

// the arrays of the null. The words of one folded form stand together in `order`, from the place `first` of the form on
typedef struct
{
    unsigned int *keys;
    unsigned int *null;
    unsigned int *order;
    unsigned int *first;
    unsigned int *room;
} CaseCells;

// The words by their folded forms, in the order of the text. `room` ends with zeros
static void case_ordered(const Treebank *treebank, const CaseCells *cells)
{
    for (unsigned int word = 0u; word < treebank->word_count; word += 1u)
    {
        cells->first[treebank->folded[word] + 1u] += 1u;
    }
    for (unsigned int form = 0u; form < treebank->form_count; form += 1u)
    {
        cells->first[form + 1u] += cells->first[form];
        cells->room[form] = 0u;
    }
    for (unsigned int word = 0u; word < treebank->word_count; word += 1u)
    {
        const unsigned int form = treebank->folded[word];
        cells->order[cells->first[form] + cells->room[form]] = word;
        cells->room[form] += 1u;
    }
}

// One draw of the null. The keys of each folded form take a drawn order, and the forms come as the text has them. It is
// the draw of random.shuffle of Python
static void case_drawn(const Treebank *treebank, const CaseCells *cells, ZetaTwister *twister)
{
    for (unsigned int word = 0u; word < treebank->word_count; word += 1u)
    {
        cells->null[word] = cells->keys[word];
    }
    for (unsigned int word = 0u; word < treebank->word_count; word += 1u)
    {
        const unsigned int form = treebank->folded[word];
        const unsigned int *const words = &cells->order[cells->first[form]];
        if (words[0] != word)
        {
            continue;
        }
        for (unsigned int at = cells->first[form + 1u] - cells->first[form]; at > 1u; at -= 1u)
        {
            const unsigned int other = twister_below(twister, at);
            const unsigned int held = cells->null[words[at - 1u]];
            cells->null[words[at - 1u]] = cells->null[words[other]];
            cells->null[words[other]] = held;
        }
    }
}

// The measurement of a treebank into `row`. 1, or 0 where the pool cannot meet a cell
static int case_measured(const Treebank *treebank, ZetaTwister *twister, CaseRow *row)
{
    const unsigned long long words = treebank->word_count;
    // one cell of the five arrays, to the end of this call: the temporary tier
    unsigned int *const cell = (unsigned int *)platform_cell_cleared(
        (3ULL * words) + (2ULL * treebank->form_count) + 1ULL, EMBED_SIZEOF(unsigned int), CASE_PLACE,
        PLATFORM_TIER_TEMPORARY);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    const CaseCells cells = {.keys = cell,
                             .null = &cell[words],
                             .order = &cell[2ULL * words],
                             .first = &cell[3ULL * words],
                             .room = &cell[(3ULL * words) + treebank->form_count + 1ULL]};
    for (unsigned int sentence = 0u; sentence < treebank->sentence_count; sentence += 1u)
    {
        for (unsigned int word = treebank->starts[sentence]; word < treebank->starts[sentence + 1u]; word += 1u)
        {
            cells.keys[word] = (word == treebank->starts[sentence]) ? treebank->folded[word] : treebank->written[word];
        }
    }
    case_ordered(treebank, &cells);
    row->words = treebank->word_count;
    row->folded = case_readings(treebank, treebank->folded, cells.room, &row->folded_keys);
    row->written = case_readings(treebank, cells.keys, cells.room, &row->written_keys);
    double draws[CASE_DRAWS];
    int ok = (row->folded >= 0.0) && (row->written >= 0.0);
    for (unsigned int draw = 0u; ok && (draw < CASE_DRAWS); draw += 1u)
    {
        unsigned int used = 0u;
        case_drawn(treebank, &cells, twister);
        draws[draw] = case_readings(treebank, cells.null, cells.room, &used);
        ok = draws[draw] >= 0.0;
        row->null += draws[draw] / (double)CASE_DRAWS;
    }
    double squares = 0.0;
    for (unsigned int draw = 0u; ok && (draw < CASE_DRAWS); draw += 1u)
    {
        squares += (draws[draw] - row->null) * (draws[draw] - row->null);
    }
    row->scatter = arith_root(squares / (double)CASE_DRAWS);
    platform_cell_released(cell, CASE_PLACE);
    return ok;
}

// how much larger the vocabulary is with case, in percent
static double case_grew(const CaseRow *row)
{
    return (100.0 * ((double)row->written_keys - (double)row->folded_keys)) / (double)row->folded_keys;
}

static void case_rows_put(VerbaLinea *line, const CaseRow *rows, unsigned int count)
{
    static const char *const heads[6] = {"keys up", "folded", "written", "null", "spread", "left over"};
    mmgr_line_put(line, "  ");
    language_report_name(line, "language", 12u);
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        language_report_name(line, heads[at], 9u);
    }
    mmgr_line_put(line, heads[5]);
    mmgr_line_ch(line, '\n');
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const double values[4] = {rows[at].folded, rows[at].written, rows[at].null, rows[at].scatter};
        mmgr_line_put(line, "  ");
        language_report_name(line, treebank_language(rows[at].language)->language, 12u);
        language_report_number(line, case_grew(&rows[at]), 1u, 9u);
        mmgr_line_ch(line, ' ');
        for (unsigned int value = 0u; value < 4u; value += 1u)
        {
            language_report_number(line, values[value], 4u, 9u);
            mmgr_line_ch(line, ' ');
        }
        mmgr_line_fixed(line, rows[at].null - rows[at].written, 4u, 0u, EMBED_TRUE);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n  keys up is how much bigger the vocabulary gets when case is retained\n"
                        "  folded, written and null are readings per word from the second word on\n"
                        "  spread is the scatter across ");
    mmgr_line_decimal(line, CASE_DRAWS, 1u);
    mmgr_line_put(line, " draws of the null\n"
                        "  left over is the null minus the written count, negative where\n"
                        "  the kept capitals bought nothing that a random split would not\n"
                        "\n  every corpus cut to ");
    mmgr_line_decimal(line, TREEBANK_CAP, 1u);
    mmgr_line_put(line, " tokens, on whole sentences\n");
}

// Every language below the cap, in the order of the names
static void case_short_put(VerbaLinea *line, const CaseRow *rows, unsigned int count)
{
    for (unsigned int language = 0u; language < TREEBANK_LANGUAGES; language += 1u)
    {
        for (unsigned int at = 0u; at < count; at += 1u)
        {
            if ((rows[at].language != language) || (rows[at].words == TREEBANK_CAP))
            {
                continue;
            }
            mmgr_line_put(line, "  ");
            mmgr_line_put(line, treebank_language(language)->language);
            mmgr_line_put(line, " holds only ");
            mmgr_line_decimal(line, rows[at].words, 1u);
            mmgr_line_put(line, " and is under-sampled against the rest\n");
        }
    }
}

static void case_worth_put(VerbaLinea *line, const CaseRow *rows, unsigned int count)
{
    mmgr_line_put(line, "\n  the null moves by almost nothing across draws. A count of its scatter\n"
                        "  measures how steady the null is and is not the size of the effect. What\n"
                        "  the branch is worth is the survival, against the keys it costs to take it\n\n  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, "what it capitalizes", 26u);
    mmgr_line_put(line, "what the branch is worth\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const TreebankLanguage *const language = treebank_language(rows[at].language);
        const double beats = rows[at].null - rows[at].written;
        const double grew = case_grew(&rows[at]);
        mmgr_line_put(line, "  ");
        language_report_name(line, language->language, 12u);
        language_report_name(line, language->capitals, 26u);
        if (beats <= 0.0)
        {
            mmgr_line_put(line, "nothing a random split would not have bought\n");
            continue;
        }
        mmgr_line_fixed(line, beats, 4u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " for ");
        mmgr_line_fixed(line, grew, 1u, 0u, EMBED_FALSE);
        mmgr_line_put(line, "% more keys, ");
        mmgr_line_fixed(line, (grew != 0.0) ? (beats / grew) : arith_nan(), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " per percent\n");
    }
}

// The table of the rows for cluster_branch.c. 1, or 0 where it does not fit or the system does not write it
static int case_table_written(const CaseRow *rows, unsigned int count)
{
    char table[CASE_TABLE_BYTES];
    VerbaLinea line = mmgr_line_over(table, CASE_TABLE_BYTES);
    mmgr_line_put(&line, "language,family,keys_up,folded,written,null,survival\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const TreebankLanguage *const language = treebank_language(rows[at].language);
        const double values[5] = {case_grew(&rows[at]), rows[at].folded, rows[at].written, rows[at].null,
                                  rows[at].null - rows[at].written};
        mmgr_line_put(&line, language->language);
        mmgr_line_ch(&line, ',');
        // the family is what the note has before its comma
        for (unsigned int letter = 0u; language->capitals[letter] != ','; letter += 1u)
        {
            mmgr_line_ch(&line, language->capitals[letter]);
        }
        for (unsigned int value = 0u; value < 5u; value += 1u)
        {
            mmgr_line_ch(&line, ',');
            mmgr_line_fixed(&line, values[value], 4u, 0u, EMBED_FALSE);
        }
        mmgr_line_ch(&line, '\n');
    }
    const int fits = mmgr_line_ok(&line);
    return fits && platform_file_written(CASE_TABLE, table, mmgr_line_finish(&line));
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    CaseRow rows[TREEBANK_LANGUAGES];
    CaseRow spare[TREEBANK_LANGUAGES];
    ZetaTwister twister;
    unsigned int count = 0u;
    // one generator goes through every language, in the order of their names
    twister_seed(&twister, CASE_SEED);
    for (unsigned int language = 0u; language < TREEBANK_LANGUAGES; language += 1u)
    {
        Treebank treebank;
        const int read = treebank_language_read(folder, language, TREEBANK_CAP, CASE_PLACE, &treebank);
        int ok = read >= 0;
        if ((read > 0) && (treebank.word_count >= TREEBANK_WORDS_LEAST))
        {
            rows[count] = (CaseRow){.language = language};
            ok = case_measured(&treebank, &twister, &rows[count]);
            count += 1u;
        }
        if (read > 0)
        {
            treebank_released(&treebank);
        }
        if (!ok)
        {
            mmgr_line_put(line, "  a treebank did not read, or the pool cannot hold it\n");
            return 1;
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = rows, .bytes = EMBED_SIZEOF(CaseRow), .scratch = spare,
                     .count = (embed_word)count, .order = case_order);
    case_rows_put(line, rows, count);
    case_short_put(line, rows, count);
    case_worth_put(line, rows, count);
    if (!case_table_written(rows, count))
    {
        mmgr_line_put(line, "\n  the table did not write to " CASE_TABLE "\n");
        return 1;
    }
    mmgr_line_put(line, "\n  written to " CASE_TABLE "\n");
    return 0;
}
