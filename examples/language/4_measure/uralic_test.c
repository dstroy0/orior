// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-043
//
// Descent apart from contact, on a family that has one without the other. For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh uralic_test [corpora]
//
// The result on the families of Europe cannot tell descent from contact, as the two travel together there. Every pair
// that the measurement grouped right shares an alphabet and a thousand years of loans. Dravidian has the descent
// without the contact, and the measurement turned the family over there. The cause was English in the files.
//
// Uralic separates the two. Finnish and Estonian are on the Baltic, among Germanic and Baltic neighbors. Hungarian is
// in central Europe, among Slavic, German and Turkic, two thousand kilometers from its nearest relative. They are one
// family by descent and share almost nothing by contact.
//
// The prediction is sharp in both directions. If the measurement follows contact, Hungarian goes to German, Polish or
// Czech, and Finnish goes to Swedish. If it follows descent, Hungarian goes to Finnish or Estonian across all that
// distance.
//
// Every text goes through the gate. English in the files turned over the last family that came out so.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/text_corpus/text_corpus.h"
#include "memoria_operor/memoria_operor.h"

#include "../language_report.h"

#define URALIC_PLACE platform_place_g_program_owner
#define URALIC_LENGTH 90000u
#define URALIC_RANKS 64u
#define URALIC_WIDTH (URALIC_RANKS * URALIC_RANKS)
#define URALIC_LANGUAGES 14u
#define URALIC_FAMILY 3u
#define URALIC_PREFIXES 5u
// the most notes that the report prints, and the room of one
#define URALIC_NOTES 6u
#define URALIC_NOTE 256u

// The languages in the order of their names. The ones of URALIC_FAMILY are the family, and the others are the
// neighbors that it borrowed from
static const char *const s_languages[URALIC_LANGUAGES] = {
    "czech", "danish",  "dutch",    "estonian", "finnish",   "german",  "hungarian",
    "norwegian", "polish", "romanian", "russian",  "slovenian", "swedish", "turkish"};
// the family in the order of the report
static const char *const s_family[URALIC_FAMILY] = {"finnish", "estonian", "hungarian"};
// the prefixes in the order of the names of the files
static const char *const s_prefixes[URALIC_PREFIXES] = {"cc_", "lang_", "para2_", "para_", "wiki_"};

typedef struct
{
    char text[URALIC_NOTES][URALIC_NOTE];
    unsigned int count;
} UralicNotes;

// the texts of one language at 4 bytes a symbol and three times the length, its ranks, and a square for each language
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 27u;
}

// 1 where `rest`, the name after the language, is empty, or "_" and digits alone
static int uralic_numbered(const char *rest)
{
    if (rest[0] == '\0')
    {
        return 1;
    }
    const embed_word digits = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &rest[1],
                                         .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "0123456789", .other_cap = 11u);
    return (rest[0] == '_') && (digits != 0u) && (rest[1u + digits] == '\0');
}

static void uralic_note(UralicNotes *notes, const char *label, unsigned int count)
{
    if (notes->count == URALIC_NOTES)
    {
        return;
    }
    VerbaLinea words = mmgr_line_over(notes->text[notes->count], URALIC_NOTE);
    mmgr_line_put(&words, label);
    mmgr_line_put(&words, ".txt passed the gate and holds only ");
    mmgr_line_decimal(&words, count, 1u);
    mmgr_line_put(&words, " characters, under the ");
    mmgr_line_decimal(&words, URALIC_LENGTH, 1u);
    mmgr_line_put(&words, " needed");
    (void)mmgr_line_finish(&words);
    notes->count += 1u;
}

// Every text of one prefix and one language, its square added to `sum` and counted in `held`. 1, or 0 where the folder
// does not read or the pool cannot meet a cell
static int uralic_gathered(const char *folder, const char *prefix, const char *language, double *sum,
                           unsigned int *held, UralicNotes *notes)
{
    char start[TEXT_CORPUS_NAME];
    double web[URALIC_WIDTH];
    TextCorpus corpus;
    VerbaLinea words = mmgr_line_over(start, TEXT_CORPUS_NAME);
    mmgr_line_put(&words, prefix);
    mmgr_line_put(&words, language);
    const embed_word length = mmgr_line_finish(&words);
    int ok = text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                               .prefix = start,
                                               .cap = URALIC_LENGTH * 3u,
                                               .skip = TEXT_CORPUS_SKIP,
                                               .place = URALIC_PLACE,
                                               .corpus = &corpus});
    if (!ok)
    {
        return 0;
    }
    for (unsigned int at = 0u; ok && (at < corpus.text_count); at += 1u)
    {
        const TextCorpusText *const text = &corpus.texts[at];
        CorpusGateText gated = {.symbols = text->symbols, .count = text->count, .place = URALIC_PLACE};
        if (!uralic_numbered(&text->label[length]) || !corpus_gate_checked(&gated, text->label, 1))
        {
            continue;
        }
        if (gated.count < URALIC_LENGTH)
        {
            uralic_note(notes, text->label, gated.count);
            continue;
        }
        const int made = language_report_web(gated.symbols, URALIC_LENGTH, URALIC_RANKS, URALIC_PLACE, web);
        ok = made != LANGUAGE_WEB_NO_ROOM;
        for (unsigned int value = 0u; (made == LANGUAGE_WEB_MADE) && (value < URALIC_WIDTH); value += 1u)
        {
            sum[value] += web[value];
        }
        *held += (made == LANGUAGE_WEB_MADE) ? 1u : 0u;
    }
    text_corpus_released(&corpus);
    return ok;
}

static int uralic_member(const char *name)
{
    const LanguageFamilyRow row = {.name = name};
    const LanguageFamilyCfg one = {.rows = &row, .row_count = 1u};
    int member = 0;
    for (unsigned int at = 0u; at < URALIC_FAMILY; at += 1u)
    {
        member = member || (language_report_row(&one, s_family[at]) == 0u);
    }
    return member;
}

// the nearest language of one of the family, and the next after it
static void uralic_nearest_put(VerbaLinea *line, const LanguageFamilyCfg *field, unsigned int row)
{
    const unsigned int nearest = language_family_nearest(field, row);
    unsigned int second = field->row_count;
    for (unsigned int other = 0u; other < field->row_count; other += 1u)
    {
        if ((other != row) && (other != nearest) &&
            ((second == field->row_count) ||
             (language_report_apart(field, row, other) < language_report_apart(field, row, second))))
        {
            second = other;
        }
    }
    mmgr_line_put(line, "  ");
    language_report_name(line, field->rows[row].name, 12u);
    language_report_name(line, field->rows[nearest].name, 14u);
    language_report_number(line, language_report_apart(field, row, nearest), 4u, 10u);
    mmgr_line_put(line,
                  uralic_member(field->rows[nearest].name) ? " its own family\n" : " a neighbor it borrowed from\n");
    if (second != field->row_count)
    {
        mmgr_line_put(line, "      then ");
        mmgr_line_put(line, field->rows[second].name);
        mmgr_line_put(line, " at ");
        mmgr_line_fixed(line, language_report_apart(field, row, second), 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
}

static void uralic_mean_put(VerbaLinea *line, const char *label, double mean, unsigned int pairs)
{
    mmgr_line_put(line, label);
    mmgr_line_fixed(line, mean, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " over ");
    mmgr_line_decimal(line, pairs, 1u);
    mmgr_line_put(line, " pairs\n");
}

// the mean distance in the family against the mean distance to the neighbors
static void uralic_means_put(VerbaLinea *line, const LanguageFamilyCfg *field)
{
    double within = 0.0;
    double across = 0.0;
    unsigned int within_pairs = 0u;
    unsigned int across_pairs = 0u;
    for (unsigned int one = 0u; one < field->row_count; one += 1u)
    {
        for (unsigned int other = 0u; other < field->row_count; other += 1u)
        {
            const int member = uralic_member(field->rows[other].name);
            if ((one == other) || !uralic_member(field->rows[one].name) || (member && (other < one)))
            {
                continue;
            }
            const double apart = language_report_apart(field, one, other);
            within += member ? apart : 0.0;
            within_pairs += member ? 1u : 0u;
            across += member ? 0.0 : apart;
            across_pairs += member ? 0u : 1u;
        }
    }
    within /= (within_pairs != 0u) ? (double)within_pairs : 1.0;
    across /= (across_pairs != 0u) ? (double)across_pairs : 1.0;
    uralic_mean_put(line, "\n  uralic to uralic       ", within, within_pairs);
    uralic_mean_put(line, "  uralic to its neighbors ", across, across_pairs);
    mmgr_line_put(line, "  descent beats contact here: ");
    mmgr_line_put(line, (within < across) ? "yes\n" : "no\n");
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    // The mean squares last to the end of the program, past the cells of each text: the persistent tier
    double *const values = (double *)platform_cell_cleared((unsigned long long)URALIC_LANGUAGES * URALIC_WIDTH,
                                                           EMBED_SIZEOF(double), URALIC_PLACE,
                                                           PLATFORM_TIER_PERSISTENT);
    unsigned int held[URALIC_LANGUAGES] = {0u};
    UralicNotes notes = {.count = 0u};
    int ok = values != EMBED_NULL;
    for (unsigned int prefix = 0u; prefix < URALIC_PREFIXES; prefix += 1u)
    {
        for (unsigned int at = 0u; ok && (at < URALIC_LANGUAGES); at += 1u)
        {
            ok = uralic_gathered(folder, s_prefixes[prefix], s_languages[at],
                                 &values[(unsigned long long)at * URALIC_WIDTH], &held[at], &notes);
        }
    }
    if (!ok)
    {
        mmgr_line_put(line, "  the texts did not read, or the pool cannot hold the measurement\n");
        return 1;
    }
    LanguageFamilyRow rows[URALIC_LANGUAGES];
    unsigned int kept = 0u;
    unsigned int members = 0u;
    for (unsigned int at = 0u; at < URALIC_LANGUAGES; at += 1u)
    {
        double *const mean = &values[(unsigned long long)at * URALIC_WIDTH];
        for (unsigned int value = 0u; (held[at] != 0u) && (value < URALIC_WIDTH); value += 1u)
        {
            mean[value] /= (double)held[at];
        }
        if (held[at] != 0u)
        {
            rows[kept] = (LanguageFamilyRow){.name = s_languages[at], .values = mean};
            members += uralic_member(s_languages[at]) ? 1u : 0u;
            kept += 1u;
        }
    }
    if (members < 2u)
    {
        mmgr_line_put(line, "  only ");
        mmgr_line_decimal(line, members, 1u);
        mmgr_line_put(line, " uralic languages loaded\n");
        return 0;
    }
    const LanguageFamilyCfg field = {.rows = rows, .row_count = kept, .width = URALIC_WIDTH};
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, kept, 1u);
    mmgr_line_put(line, " languages loaded, ");
    mmgr_line_decimal(line, members, 1u);
    mmgr_line_put(line, " of them uralic, each read from ");
    mmgr_line_decimal(line, URALIC_LENGTH, 1u);
    mmgr_line_put(line, " characters\n\n");
    for (unsigned int at = 0u; at < notes.count; at += 1u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put(line, notes.text[at]);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, "nearest", 14u);
    language_report_name(line, "distance", 10u);
    mmgr_line_put(line, "what that is\n");
    for (unsigned int at = 0u; at < URALIC_FAMILY; at += 1u)
    {
        const unsigned int row = language_report_row(&field, s_family[at]);
        if (row < kept)
        {
            uralic_nearest_put(line, &field, row);
        }
    }
    uralic_means_put(line, &field);
    return 0;
}
