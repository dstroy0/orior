// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-039
//
// The frequencies out of the measurement, with what follows what left in it. For Section 4.13 of
// theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh structural_web [corpora]
//
// The square of which character follows which holds two things at once. The frequencies say how often a text uses each
// character. They belong to a script and its conventions before they belong to a language. What follows what, given
// those frequencies, is about how the language works.
//
// Every result of this section shows that the first one leads. Two Chinese texts of one language in two character sets
// are twice as far apart as two in one set. Tamil and Malayalam are the closest pair of their family, and are the
// widest apart of seven. Malayalam took Sanskrit characters into its script, and Tamil did not.
//
// The joint counts over the product of the two marginals remove that first part. What stays is how far each pair is
// from what the frequencies alone give. It is zero everywhere for a text with no structure past its counts.
//
// The prediction comes from what the other results say of the frequencies. Tamil and Malayalam must close up, and so
// must the two Chinese character sets. Zulu and Xhosa must hold, as their closeness is not a matter of inventory.
#include "compute/instrument/corpus_gate/corpus_gate.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"

#include "../language_report.h"

#define STRUCTURAL_PLACE platform_place_g_program_owner
#define STRUCTURAL_RANKS 48u
#define STRUCTURAL_WIDTH (STRUCTURAL_RANKS * STRUCTURAL_RANKS)
#define STRUCTURAL_SMOOTH 0.5
#define STRUCTURAL_PAIRS 3u
// the most characters of a name in the label of a pair
#define STRUCTURAL_NAME 12u

typedef struct
{
    const char *left;
    const char *right;
    const char *note;
} StructuralPair;

// a group of texts: its prefix, the symbols to read and to keep, its title and its pairs
typedef struct
{
    const char *prefix;
    unsigned int cap;
    unsigned int cut;
    const char *title;
    StructuralPair pairs[STRUCTURAL_PAIRS];
} StructuralGroup;

static const StructuralGroup s_groups[] = {
    {"drav_",
     900000u,
     300000u,
     "the family whose scripts diverged",
     {{"tamil", "malayalam", "closest pair in the family"},
      {"kannada", "malayalam", "same family, further off"},
      {"tamil", "hindi", "different family"}}},
    {"afr_",
     1400000u,
     700000u,
     "the family whose script is shared",
     {{"zulu", "xhosa", "closest pair, and it was found"},
      {"zulu", "shona", "same family, further off"},
      {"zulu", "somali", "different family"}}},
    {"sinitic_",
     200000u,
     45000u,
     "one language in two character sets",
     {{"simplified", "traditional", "same language, characters swapped"},
      {"traditional", "hongkong", "same language, same characters"},
      {EMBED_NULL, EMBED_NULL, EMBED_NULL}}},
};

#define STRUCTURAL_GROUPS (EMBED_SIZEOF(s_groups) / EMBED_SIZEOF(s_groups[0]))

// the texts of one group at 4 bytes a symbol, its ranks, and two squares for each text
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// the mean distance between two rows, or 1 where there are not two
static double structural_spread(const LanguageFamilyCfg *field)
{
    double sum = 0.0;
    unsigned int pairs = 0u;
    for (unsigned int one = 0u; one < field->row_count; one += 1u)
    {
        for (unsigned int other = one + 1u; other < field->row_count; other += 1u)
        {
            sum += language_report_apart(field, one, other);
            pairs += 1u;
        }
    }
    return (pairs != 0u) ? (sum / (double)pairs) : 1.0;
}

static void structural_pairs_put(VerbaLinea *line, const StructuralGroup *group, const LanguageFamilyCfg *plain,
                                 const LanguageFamilyCfg *built)
{
    const double plain_scale = structural_spread(plain);
    const double built_scale = structural_spread(built);
    mmgr_line_put(line, "\n  ");
    mmgr_line_put(line, group->title);
    mmgr_line_put(line, "\n    ");
    language_report_name(line, "", 30u);
    language_report_name(line, "as counts", 11u);
    mmgr_line_put(line, "frequencies out\n");
    for (unsigned int at = 0u; (at < STRUCTURAL_PAIRS) && (group->pairs[at].left != EMBED_NULL); at += 1u)
    {
        const StructuralPair *const pair = &group->pairs[at];
        const unsigned int left = language_report_row(plain, pair->left);
        const unsigned int right = language_report_row(plain, pair->right);
        if ((left == plain->row_count) || (right == plain->row_count))
        {
            continue;
        }
        const double first = language_report_apart(plain, left, right) / plain_scale;
        const double second = language_report_apart(built, left, right) / built_scale;
        char label[32];
        VerbaLinea words = mmgr_line_over(label, EMBED_SIZEOF(label));
        (void)mmgr_line_put_max(&words, pair->left, STRUCTURAL_NAME);
        mmgr_line_put(&words, " to ");
        (void)mmgr_line_put_max(&words, pair->right, STRUCTURAL_NAME);
        (void)mmgr_line_finish(&words);
        mmgr_line_put(line, "    ");
        language_report_name(line, label, 30u);
        language_report_number(line, first, 3u, 11u);
        mmgr_line_ch(line, ' ');
        mmgr_line_fixed(line, second, 3u, 0u, EMBED_FALSE);
        mmgr_line_put(line, (second < first) ? "  closer  " : "  further  ");
        mmgr_line_put(line, pair->note);
        mmgr_line_ch(line, '\n');
    }
}

// Both squares of a text into `plain` and `built`: LANGUAGE_WEB_MADE, LANGUAGE_WEB_NONE or LANGUAGE_WEB_NO_ROOM
static int structural_webs(const TextCorpusText *text, unsigned int cut, double *plain, double *built)
{
    double sums[2u * STRUCTURAL_RANKS];
    SymbolRanking ranking;
    if (!symbol_ranking_made(&(SymbolRankingCfg){
            .symbols = text->symbols, .count = cut, .place = STRUCTURAL_PLACE, .ranking = &ranking}))
    {
        return LANGUAGE_WEB_NO_ROOM;
    }
    const int made = symbol_web(&ranking, STRUCTURAL_RANKS, plain) ? LANGUAGE_WEB_MADE : LANGUAGE_WEB_NONE;
    symbol_web_structural(&ranking, STRUCTURAL_RANKS, STRUCTURAL_SMOOTH, built, sums);
    symbol_ranking_released(&ranking);
    return made;
}

// One group read, measured and reported. 1, or 0 where the texts do not read or the pool cannot meet a cell
static int structural_group(VerbaLinea *line, const char *folder, const StructuralGroup *group)
{
    TextCorpus corpus;
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = group->prefix,
                                           .cap = group->cap,
                                           .least = group->cut,
                                           .place = STRUCTURAL_PLACE,
                                           .corpus = &corpus}))
    {
        return 0;
    }
    // One text more keeps a cell of no texts from no bytes. The cells go back at the end of this call: the temporary
    // tier
    const unsigned long long room = (unsigned long long)corpus.text_count + 1ULL;
    double *const values = (double *)platform_cell_cleared(room * 2ULL * STRUCTURAL_WIDTH, EMBED_SIZEOF(double),
                                                           STRUCTURAL_PLACE, PLATFORM_TIER_TEMPORARY);
    LanguageFamilyRow *const rows = (LanguageFamilyRow *)platform_cell_cleared(
        room * 2ULL, EMBED_SIZEOF(LanguageFamilyRow), STRUCTURAL_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = (values != EMBED_NULL) && (rows != EMBED_NULL);
    unsigned int kept = 0u;
    for (unsigned int at = 0u; ok && (at < corpus.text_count); at += 1u)
    {
        const TextCorpusText *const text = &corpus.texts[at];
        CorpusGateText gated = {.symbols = text->symbols, .count = text->count, .place = STRUCTURAL_PLACE};
        if (!corpus_gate_checked(&gated, text->label, 0))
        {
            continue;
        }
        double *const plain = &values[2ULL * kept * STRUCTURAL_WIDTH];
        double *const built = &plain[STRUCTURAL_WIDTH];
        const int made = structural_webs(text, group->cut, plain, built);
        ok = made != LANGUAGE_WEB_NO_ROOM;
        if (made == LANGUAGE_WEB_MADE)
        {
            const char *const name = corpus.languages[text->language].name;
            rows[kept] = (LanguageFamilyRow){.name = name, .values = plain};
            rows[room + kept] = (LanguageFamilyRow){.name = name, .values = built};
            kept += 1u;
        }
    }
    if (ok)
    {
        const LanguageFamilyCfg plain = {.rows = rows, .row_count = kept, .width = STRUCTURAL_WIDTH};
        const LanguageFamilyCfg built = {.rows = &rows[room], .row_count = kept, .width = STRUCTURAL_WIDTH};
        structural_pairs_put(line, group, &plain, &built);
    }
    platform_cell_released(rows, STRUCTURAL_PLACE);
    platform_cell_released(values, STRUCTURAL_PLACE);
    text_corpus_released(&corpus);
    return ok;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    mmgr_line_put(line, "  distances are given against the average distance of their own reading,\n"
                        "  since the two readings are not in the same units\n");
    for (unsigned int at = 0u; at < STRUCTURAL_GROUPS; at += 1u)
    {
        if (!structural_group(line, folder, &s_groups[at]))
        {
            mmgr_line_put(line, "  the texts did not read, or the pool cannot hold the measurement\n");
            return 1;
        }
    }
    return 0;
}
