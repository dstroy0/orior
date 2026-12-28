// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-028
//
// The test with no excuse left in it, for Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh nguni_test [corpora]
//
// Every other failure had somewhere to hide. Tamil and Malayalam are near, and came out the widest apart of seven, but
// their scripts encode different distinctions. Uralic lost its family, but its members have had a thousand years of
// unlike neighbors. For Chinese, the collection of a text moved the measurement more than the language did.
//
// Zulu and Xhosa remove all of it. Both are Nguni, and their speakers understand each other in part. Both use the same
// Latin alphabet, and both texts are one translated work, with one content, one register and one brief to translators.
//
// Shona is Bantu and further off, which gives the family a shape and not a pair alone. Somali, Amharic and
// Wolof are three other families of the same continent. The pair has to beat those three.
//
// If the measurement pairs Zulu with Xhosa, it can see a close relation when nothing in the script interferes. If it
// does not, the other failures were never about scripts, and it does not see language.
#include "compute/instrument/text_corpus/text_corpus.h"

#include "../language_report.h"

#define NGUNI_PLACE platform_place_g_program_owner
#define NGUNI_LENGTH 700000u
#define NGUNI_RANKS 64u
#define NGUNI_WIDTH (NGUNI_RANKS * NGUNI_RANKS)
#define NGUNI_LEAST 5u
#define NGUNI_LANGUAGES 7u

typedef enum
{
    NGUNI_BANTU,
    NGUNI_CUSHITIC,
    NGUNI_SEMITIC,
    NGUNI_ATLANTIC,
    NGUNI_GERMANIC,
    NGUNI_UNKNOWN
} NguniFamily;

// a language and its family
typedef struct
{
    const char *language;
    NguniFamily family;
} NguniLanguage;

static const NguniLanguage s_languages[NGUNI_LANGUAGES] = {
    {"zulu", NGUNI_BANTU},      {"xhosa", NGUNI_BANTU},    {"shona", NGUNI_BANTU},        {"somali", NGUNI_CUSHITIC},
    {"amharic", NGUNI_SEMITIC}, {"wolof", NGUNI_ATLANTIC}, {"afrikaans", NGUNI_GERMANIC},
};

// the texts at 4 bytes a symbol and twice the length, their ranks, and a square for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// the family of a row, or NGUNI_UNKNOWN where the table has none
static NguniFamily nguni_family(const LanguageFamilyCfg *field, unsigned int row)
{
    const LanguageFamilyCfg one = {.rows = &field->rows[row], .row_count = 1u};
    for (unsigned int at = 0u; at < NGUNI_LANGUAGES; at += 1u)
    {
        if (language_report_row(&one, s_languages[at].language) == 0u)
        {
            return s_languages[at].family;
        }
    }
    return NGUNI_UNKNOWN;
}

// The nearest language of each, and how many with a relative there sit nearest one
static void nguni_nearest_put(VerbaLinea *line, const LanguageFamilyCfg *field, unsigned int *right,
                              unsigned int *scored)
{
    mmgr_line_put(line, "\n  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, "nearest", 14u);
    language_report_name(line, "distance", 10u);
    mmgr_line_put(line, "same family\n");
    for (unsigned int row = 0u; row < field->row_count; row += 1u)
    {
        const unsigned int nearest = language_family_nearest(field, row);
        const NguniFamily family = nguni_family(field, row);
        unsigned int members = 0u;
        for (unsigned int other = 0u; other < field->row_count; other += 1u)
        {
            members += (nguni_family(field, other) == family) ? 1u : 0u;
        }
        const int hit = nguni_family(field, nearest) == family;
        mmgr_line_put(line, "  ");
        language_report_name(line, field->rows[row].name, 12u);
        language_report_name(line, field->rows[nearest].name, 14u);
        language_report_number(line, language_report_apart(field, row, nearest), 4u, 10u);
        mmgr_line_ch(line, ' ');
        if (members < 2u)
        {
            mmgr_line_put(line, "only one of its family here\n");
            continue;
        }
        *scored += 1u;
        *right += hit ? 1u : 0u;
        mmgr_line_put(line, hit ? "yes\n" : "no\n");
    }
}

// the pair against every other distance of either of them
static void nguni_pair_put(VerbaLinea *line, const LanguageFamilyCfg *field, unsigned int zulu, unsigned int xhosa)
{
    const double pair = language_report_apart(field, zulu, xhosa);
    double sum = 0.0;
    double least = 0.0;
    unsigned int count = 0u;
    for (unsigned int row = 0u; row < field->row_count; row += 1u)
    {
        if ((row == zulu) || (row == xhosa))
        {
            continue;
        }
        const double from_zulu = language_report_apart(field, zulu, row);
        const double from_xhosa = language_report_apart(field, xhosa, row);
        const double nearer = (from_xhosa < from_zulu) ? from_xhosa : from_zulu;
        least = ((count == 0u) || (nearer < least)) ? nearer : least;
        sum += from_zulu + from_xhosa;
        count += 2u;
    }
    mmgr_line_put(line, "\n  zulu to xhosa                 ");
    mmgr_line_fixed(line, pair, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, "\n  either of them to anything else ");
    mmgr_line_fixed(line, sum / (double)count, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " on average, ");
    mmgr_line_fixed(line, least, 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, " at closest\n  the closest pair in the family is the closest pair measured: ");
    mmgr_line_put(line, (pair < least) ? "yes\n" : "no\n");
}

// The square of each text into the rows, at the length or at its own. The count of the rows, or -1 where the pool
// cannot meet a cell
static int nguni_rows(VerbaLinea *line, const TextCorpus *corpus, LanguageFamilyRow *rows, double *values)
{
    int kept = 0;
    for (unsigned int at = 0u; at < corpus->text_count; at += 1u)
    {
        const TextCorpusText *const text = &corpus->texts[at];
        const char *const name = corpus->languages[text->language].name;
        const int shorter = text->count < NGUNI_LENGTH;
        if (shorter)
        {
            mmgr_line_put(line, "  ");
            language_report_name(line, name, 12u);
            mmgr_line_put(line, "holds ");
            mmgr_line_decimal(line, text->count, 1u);
            mmgr_line_put(line, " characters, under the ");
            mmgr_line_decimal(line, NGUNI_LENGTH, 1u);
            mmgr_line_put(line, " wanted, used at its length\n");
        }
        double *const web = &values[(unsigned long long)kept * NGUNI_WIDTH];
        const int made =
            language_report_web(text->symbols, shorter ? text->count : NGUNI_LENGTH, NGUNI_RANKS, NGUNI_PLACE, web);
        if (made == LANGUAGE_WEB_NO_ROOM)
        {
            return -1;
        }
        if (made == LANGUAGE_WEB_MADE)
        {
            rows[kept] = (LanguageFamilyRow){.name = name, .values = web};
            kept += 1;
        }
    }
    return kept;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "afr_",
                                           .cap = NGUNI_LENGTH * 2u,
                                           .place = NGUNI_PLACE,
                                           .corpus = &corpus}))
    {
        mmgr_line_put(line, "  the corpora did not read\n");
        return 1;
    }
    // Both cells last to the end of the program and grow with the corpus: the persistent tier. One text more keeps a
    // cell of no texts from no bytes
    double *const values =
        (double *)platform_cell_cleared(((unsigned long long)corpus.text_count + 1ULL) * NGUNI_WIDTH,
                                        EMBED_SIZEOF(double), NGUNI_PLACE, PLATFORM_TIER_PERSISTENT);
    LanguageFamilyRow *const rows = (LanguageFamilyRow *)platform_cell_cleared(
        (unsigned long long)corpus.text_count + 1ULL, EMBED_SIZEOF(LanguageFamilyRow), NGUNI_PLACE,
        PLATFORM_TIER_PERSISTENT);
    const int kept = ((values != EMBED_NULL) && (rows != EMBED_NULL)) ? nguni_rows(line, &corpus, rows, values) : -1;
    if (kept < 0)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    const LanguageFamilyCfg field = {.rows = rows, .row_count = (unsigned int)kept, .width = NGUNI_WIDTH};
    if (field.row_count < NGUNI_LEAST)
    {
        mmgr_line_put(line, "  too few languages loaded\n");
        return 0;
    }
    mmgr_line_ch(line, '\n');
    language_report_distances(line, &field);
    unsigned int right = 0u;
    unsigned int scored = 0u;
    nguni_nearest_put(line, &field, &right, &scored);
    const unsigned int zulu = language_report_row(&field, "zulu");
    const unsigned int xhosa = language_report_row(&field, "xhosa");
    if ((zulu < field.row_count) && (xhosa < field.row_count))
    {
        nguni_pair_put(line, &field, zulu, xhosa);
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, right, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, scored, 1u);
    mmgr_line_put(line, " languages with a relative present sit nearest one\n");
    return 0;
}
