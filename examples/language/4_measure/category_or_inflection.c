// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-005
//
// How much of what a word can be is its type, and how much is its form? For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh category_or_inflection [corpora]
//
// Every other measurement counts the readings of a written word as one number, and it is two things. A form can leave
// open what type of word it is. English run is a noun and a verb, and German Essen is a meal and to eat. Or the type
// can be sure and the form open, as one written form of a Russian noun serves several cases. Those are two problems,
// and what solves one does not touch the other.
//
// The split is exact, and it multiplies. The readings of a word are the types that it can be, times the readings that
// the type leaves. Each column is the geometric mean of its factor, and so the first two multiply to the third.
//
// The reason to part them is Straits Salish. Linguists argue that it has no contrast of noun and verb in a word. Such a
// language does not stand at the open end of the first factor. It stands at one, the settled end, as one category has
// nothing to be in doubt with.
//
// The instrument would call such a language clean. Whether a root says something or names something
// still needs an answer, and this measurement does not reach the place where it comes from. A low first factor is no
// result until something says what made it.
//
// What settles a word of Straits Salish is not in the text. The sense there follows the season and the state of the
// land, which the speakers of one place share. Every measurement here takes it that a string settles its words. That is
// a property of the languages of this test, and not of language.
//
// No Salishan corpus goes through this program. The published descriptions are the right source for that family, and
// the archives of the communities are not for this work to take.
//
// The key of a word is its written form from the second word of a sentence on. The first word goes to lower case, as a
// capital there is a convention and no mark of the language. A treebank records the reading of a word where the word
// stood, and not every one that it can have. Thus every corpus goes down to one size first.
#include "base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"

#include "../language_report.h"
#include "../treebank_report.h"

#define CATEGORY_PLACE platform_place_g_program_owner

// The means of a language: of the types, of the readings that a type leaves, and of both. `mixed` is the share of the
// words whose form has more than one type
typedef struct
{
    unsigned int language;
    double category;
    double inflection;
    double whole;
    double mixed;
} CategoryRow;

// the numbers of one treebank, its texts and their sort
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// the first factor from the highest down. The sort keeps the order of two equal rows, which is that of their names
static int category_order(const void *left, const void *right)
{
    const double one = ((const CategoryRow *)left)->category;
    const double other = ((const CategoryRow *)right)->category;
    return (one == other) ? 0 : ((one > other) ? -1 : 1);
}

// The means of a treebank into `row`. 1, or 0 where the pool cannot meet a cell
static int category_measured(const Treebank *treebank, CategoryRow *row)
{
    const unsigned int words = treebank->word_count;
    // the key and the type of each word, then the readings and the types of each form, to the end of this call
    unsigned int *const keys = (unsigned int *)platform_cell_cleared(
        2ULL * ((unsigned long long)words + treebank->form_count), EMBED_SIZEOF(unsigned int), CATEGORY_PLACE,
        PLATFORM_TIER_TEMPORARY);
    if (keys == EMBED_NULL)
    {
        return 0;
    }
    unsigned int *const types = &keys[words];
    unsigned int *const readings_of = &types[words];
    unsigned int *const types_of = &readings_of[treebank->form_count];
    for (unsigned int sentence = 0u; sentence < treebank->sentence_count; sentence += 1u)
    {
        for (unsigned int word = treebank->starts[sentence]; word < treebank->starts[sentence + 1u]; word += 1u)
        {
            keys[word] = (word == treebank->starts[sentence]) ? treebank->folded[word] : treebank->written[word];
            types[word] = treebank->kinds[treebank->readings[word]];
        }
    }
    TreebankDistinctCfg distinct = {.keys = keys,
                                    .values = treebank->readings,
                                    .count = words,
                                    .key_count = treebank->form_count,
                                    .distinct = readings_of,
                                    .place = CATEGORY_PLACE};
    int ok = treebank_distinct(&distinct);
    distinct.values = types;
    distinct.distinct = types_of;
    ok = ok && treebank_distinct(&distinct);
    double sums[2] = {0.0, 0.0};
    unsigned int counted = 0u;
    unsigned int mixed = 0u;
    for (unsigned int sentence = 0u; ok && (sentence < treebank->sentence_count); sentence += 1u)
    {
        for (unsigned int word = treebank->starts[sentence] + 1u; word < treebank->starts[sentence + 1u]; word += 1u)
        {
            sums[0] += arith_log((double)types_of[keys[word]]);
            sums[1] += arith_log((double)readings_of[keys[word]]);
            mixed += (types_of[keys[word]] > 1u) ? 1u : 0u;
            counted += 1u;
        }
    }
    row->category = arith_exp(sums[0] / (double)counted);
    row->whole = arith_exp(sums[1] / (double)counted);
    row->inflection = arith_exp((sums[1] - sums[0]) / (double)counted);
    row->mixed = (double)mixed / (double)counted;
    platform_cell_released(keys, CATEGORY_PLACE);
    return ok;
}

static void category_rows_put(VerbaLinea *line, const CategoryRow *rows, unsigned int count)
{
    mmgr_line_put(line, "  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, "what it is", 27u);
    language_report_name(line, "which type", 11u);
    language_report_name(line, "which form", 11u);
    language_report_name(line, "together", 11u);
    mmgr_line_put(line, "words of two types\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const TreebankLanguage *const language = treebank_language(rows[at].language);
        mmgr_line_put(line, "  ");
        language_report_name(line, language->language, 12u);
        language_report_name(line, language->capitals, 27u);
        language_report_number(line, rows[at].category, 4u, 11u);
        mmgr_line_ch(line, ' ');
        language_report_number(line, rows[at].inflection, 4u, 11u);
        mmgr_line_ch(line, ' ');
        language_report_number(line, rows[at].whole, 4u, 11u);
        mmgr_line_ch(line, ' ');
        mmgr_line_fixed(line, rows[at].mixed, 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n  which type is how many types of word the written form can be\n"
                        "  which form is what is left once the type is settled\n"
                        "  the two multiply to together, all three as geometric means\n"
                        "  words of two types is the share of words whose form spans more than one\n"
                        "\n  where each language puts its ambiguity\n  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, "in the type", 11u);
    mmgr_line_put(line, "reading\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int open = rows[at].whole > 1.0;
        const double weight = open ? (arith_log(rows[at].category) / arith_log(rows[at].whole)) : 0.0;
        mmgr_line_put(line, "  ");
        language_report_name(line, treebank_language(rows[at].language)->language, 12u);
        if (!open)
        {
            language_report_name(line, "nan", 11u);
            mmgr_line_put(line, "carries almost no ambiguity either way\n");
            continue;
        }
        language_report_number(line, weight, 3u, 11u);
        mmgr_line_put(line, " mostly ");
        mmgr_line_put(line, (weight >= 0.5) ? "what type of word it is\n" : "which form of it this is\n");
    }
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    CategoryRow rows[TREEBANK_LANGUAGES];
    CategoryRow spare[TREEBANK_LANGUAGES];
    unsigned int count = 0u;
    for (unsigned int language = 0u; language < TREEBANK_LANGUAGES; language += 1u)
    {
        Treebank treebank;
        const int read = treebank_language_read(folder, language, TREEBANK_CAP, CATEGORY_PLACE, &treebank);
        int ok = read >= 0;
        if ((read > 0) && (treebank.word_count >= TREEBANK_WORDS_LEAST))
        {
            rows[count] = (CategoryRow){.language = language};
            ok = category_measured(&treebank, &rows[count]);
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
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = rows, .bytes = EMBED_SIZEOF(CategoryRow), .scratch = spare,
                     .count = (embed_word)count, .order = category_order);
    category_rows_put(line, rows, count);
    mmgr_line_put(line, "\n  in the type is the share of the whole taken by the category factor,\n"
                        "  measured on the logarithms since the two factors multiply\n"
                        "\n  a language with no noun and verb contrast reads as zero on this scale\n"
                        "  and as one on the category factor, because a single category cannot be\n"
                        "  ambiguous with anything. It would be called clean here while none of its\n"
                        "  interpretation had been done. A low category factor is worth nothing\n"
                        "  until it is known whether the contrast was resolved or never existed\n");
    return 0;
}
