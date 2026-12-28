// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-3-002
//
// Does the web separate written languages from generated text? For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh signature_control [corpora]
//
// The web of an alphabet puts 15 of 22 languages nearest a language of their own family. The first pairs that it
// forms are the right ones. That makes it a signature of a language. It does not say that what it measures is human.
// That is a stronger claim, and it needs a text that no one wrote.
//
// The generated corpora are that text. Each is a chain over an alphabet, at three sizes and three depths, with uniform
// and geometric weights, and one with the frequencies of English. They have a distribution, and say nothing. If the web
// sees something human, every one of them stands outside every language. If they mix in, it sees a distribution that
// writers happen to have, and a generated text can have it too.
//
// The chain with the weights of English is the sharpest, as it has the frequencies of a real language. If anything
// fools the web, that one does, and the report gives it a line of its own.
//
// Source code is a third type: people wrote it, and it is no natural language.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"

#include "../language_report.h"

#define SIGNATURE_PLACE platform_place_g_program_owner
#define SIGNATURE_RANKS 64u
#define SIGNATURE_WIDTH (SIGNATURE_RANKS * SIGNATURE_RANKS)
#define SIGNATURE_LANGUAGES_LEAST 8u
#define SIGNATURE_OTHERS_LEAST 2u
#define SIGNATURE_TYPES 3u
#define SIGNATURE_GENERATED 0u
#define SIGNATURE_LANGUAGE 1u

// A type of text and the prefix of its files. `numbered` is 1 where the names carry a number, and `bytes` where the
// files hold bytes. `whole` is 1 where the prefix
// is a part of the label
typedef struct
{
    const char *name;
    const char *prefix;
    int numbered;
    int bytes;
    int whole;
} SignatureType;

// in the order of their names, as the report has them
static const SignatureType s_types[SIGNATURE_TYPES] = {
    {"generated", "monkey_", 0, 0, 0}, {"language", "lang_", 1, 0, 0}, {"source", "csource_", 0, 1, 1}};

// the entries: a label and its mean square in each row, and the type of each
typedef struct
{
    LanguageFamilyRow *rows;
    unsigned int *types;
    unsigned int count;
} SignatureEntries;

// the texts of a type at 4 bytes a symbol, the ranks of one, and a mean square for each label
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 29u;
}

// The mean square of each label of one type, after the entries that are there. 1, or 0 where the pool has no room
static int signature_entries(const TextCorpus *corpus, unsigned int type, SignatureEntries *entries)
{
    // The labels and their squares last to the end of the program: the persistent tier
    double *const means =
        (double *)platform_cell_cleared(((unsigned long long)corpus->language_count + 1ULL) * SIGNATURE_WIDTH,
                                        EMBED_SIZEOF(double), SIGNATURE_PLACE, PLATFORM_TIER_PERSISTENT);
    double *const web = (double *)platform_cell_taken(SIGNATURE_WIDTH * EMBED_SIZEOF(double), SIGNATURE_PLACE,
                                                      PLATFORM_TIER_TEMPORARY);
    int ok = (means != EMBED_NULL) && (web != EMBED_NULL);
    for (unsigned int label = 0u; ok && (label < corpus->language_count); label += 1u)
    {
        double *const mean = &means[(unsigned long long)label * SIGNATURE_WIDTH];
        const char *name = corpus->languages[label].name;
        unsigned int held = 0u;
        for (unsigned int at = 0u; ok && (at < corpus->text_count); at += 1u)
        {
            const TextCorpusText *const text = &corpus->texts[at];
            if (text->language != label)
            {
                continue;
            }
            name = s_types[type].whole ? text->label : name;
            const int made = language_report_web(text->symbols, text->count, SIGNATURE_RANKS, SIGNATURE_PLACE, web);
            ok = made != LANGUAGE_WEB_NO_ROOM;
            for (unsigned int value = 0u; (made == LANGUAGE_WEB_MADE) && (value < SIGNATURE_WIDTH); value += 1u)
            {
                mean[value] += web[value];
            }
            held += (made == LANGUAGE_WEB_MADE) ? 1u : 0u;
        }
        for (unsigned int value = 0u; (held != 0u) && (value < SIGNATURE_WIDTH); value += 1u)
        {
            mean[value] /= (double)held;
        }
        if (held != 0u)
        {
            entries->rows[entries->count] = (LanguageFamilyRow){.name = name, .values = mean};
            entries->types[entries->count] = type;
            entries->count += 1u;
        }
    }
    platform_cell_released(web, SIGNATURE_PLACE);
    return ok;
}

static void signature_nearest_put(VerbaLinea *line, const LanguageFamilyCfg *field, const SignatureEntries *entries)
{
    unsigned int crossed = 0u;
    mmgr_line_put(line, "  ");
    language_report_name(line, "corpus", 30u);
    language_report_name(line, "type", 11u);
    language_report_name(line, "nearest", 16u);
    language_report_name(line, "distance", 11u);
    mmgr_line_put(line, "nearest is\n");
    for (unsigned int row = 0u; row < field->row_count; row += 1u)
    {
        const unsigned int nearest = language_family_nearest(field, row);
        crossed += (entries->types[nearest] != entries->types[row]) ? 1u : 0u;
        if (entries->types[row] == SIGNATURE_LANGUAGE)
        {
            continue;
        }
        mmgr_line_put(line, "  ");
        language_report_name(line, field->rows[row].name, 30u);
        language_report_name(line, s_types[entries->types[row]].name, 11u);
        language_report_name(line, field->rows[nearest].name, 16u);
        language_report_number(line, language_report_apart(field, row, nearest), 5u, 11u);
        mmgr_line_ch(line, ' ');
        mmgr_line_put(line, s_types[entries->types[nearest]].name);
        mmgr_line_ch(line, '\n');
    }
    // the mean distance inside each type, and from one to the other
    double sums[3] = {0.0, 0.0, 0.0};
    unsigned int pairs[3] = {0u, 0u, 0u};
    for (unsigned int one = 0u; one < field->row_count; one += 1u)
    {
        for (unsigned int other = one + 1u; other < field->row_count; other += 1u)
        {
            const unsigned int first = entries->types[one];
            const unsigned int second = entries->types[other];
            if ((first > SIGNATURE_LANGUAGE) || (second > SIGNATURE_LANGUAGE))
            {
                continue;
            }
            const unsigned int which = (first != second) ? 2u : ((first == SIGNATURE_LANGUAGE) ? 0u : 1u);
            sums[which] += language_report_apart(field, one, other);
            pairs[which] += 1u;
        }
    }
    static const char *const labels[3] = {"\n  mean distance among the languages      ",
                                          "  mean distance among the generated      ",
                                          "  mean distance between the two types    "};
    for (unsigned int which = 0u; which < 3u; which += 1u)
    {
        mmgr_line_put(line, labels[which]);
        mmgr_line_fixed(line, (pairs[which] != 0u) ? (sums[which] / (double)pairs[which]) : 0.0, 5u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, crossed, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, field->row_count, 1u);
    mmgr_line_put(line, " corpora have their nearest neighbor in another type\n");
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus corpora[SIGNATURE_TYPES];
    unsigned long long texts = 1ULL;
    int ok = 1;
    for (unsigned int type = 0u; ok && (type < SIGNATURE_TYPES); type += 1u)
    {
        ok = text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                               .prefix = s_types[type].prefix,
                                               .numbered = s_types[type].numbered,
                                               .bytes = s_types[type].bytes,
                                               .cap = TEXT_CORPUS_CAP,
                                               .least = TEXT_CORPUS_LEAST,
                                               .place = SIGNATURE_PLACE,
                                               .corpus = &corpora[type]});
        texts += ok ? corpora[type].text_count : 0u;
    }
    // Both cells last to the end of the program and grow with the corpora: the persistent tier
    SignatureEntries entries = {
        .rows = (LanguageFamilyRow *)platform_cell_cleared(texts, EMBED_SIZEOF(LanguageFamilyRow), SIGNATURE_PLACE,
                                                           PLATFORM_TIER_PERSISTENT),
        .types = (unsigned int *)platform_cell_cleared(texts, EMBED_SIZEOF(unsigned int), SIGNATURE_PLACE,
                                                       PLATFORM_TIER_PERSISTENT)};
    ok = ok && (entries.rows != EMBED_NULL) && (entries.types != EMBED_NULL);
    unsigned int languages = 0u;
    for (unsigned int type = 0u; ok && (type < SIGNATURE_TYPES); type += 1u)
    {
        const unsigned int before = entries.count;
        ok = signature_entries(&corpora[type], type, &entries);
        languages += (type == SIGNATURE_LANGUAGE) ? (entries.count - before) : 0u;
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the texts did not read, or the pool cannot hold the measurement\n");
        return 1;
    }
    if ((languages < SIGNATURE_LANGUAGES_LEAST) || ((entries.count - languages) < SIGNATURE_OTHERS_LEAST))
    {
        mmgr_line_put(line, "  not enough of one type to compare\n");
        return 0;
    }
    const LanguageFamilyCfg field = {.rows = entries.rows, .row_count = entries.count, .width = SIGNATURE_WIDTH};
    signature_nearest_put(line, &field, &entries);
    for (unsigned int row = 0u; row < field.row_count; row += 1u)
    {
        if ((entries.types[row] == SIGNATURE_GENERATED) &&
            EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = field.rows[row].name, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = "english", .other_cap = PLATFORM_TEXT_TO_TERMINATOR))
        {
            const unsigned int nearest = language_family_nearest(&field, row);
            mmgr_line_put(line, "  the chain given English character frequencies is nearest ");
            mmgr_line_put(line, field.rows[nearest].name);
            mmgr_line_put(line, ", which is ");
            mmgr_line_put(line, s_types[entries.types[nearest]].name);
            mmgr_line_ch(line, '\n');
            break;
        }
    }
    return 0;
}
