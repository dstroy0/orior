// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-6-003
//
// The measurement scored against a family tree that this work did not make and cannot change.
//
//   Usage:  examples/language/build_language.sh language_families [corpora]
//
// Each text goes to the language of the nearest mean of the others, and about half of 31 languages find their own. The
// common mistakes are between related languages. If that is real, the distances are not noise. The languages in groups
// by them must then give the families that philology has from shared roots.
//
// What is that agreement worth? A family tree is a reconstruction from cognates and from the correspondence of sounds.
// This is agreement with scholars, and not a check against a fact. Where the two disagree, nothing here can say which
// is wrong. The edges of cells that others published are the other type, and those are an oracle. This is a strong
// prior.
//
// The second reading takes the alphabet away. A milder form of that test moves fourteen of twenty languages to another
// nearest neighbor. It reads as if the families came from the alphabets. With no alphabet at all the rate of the
// families is the same. The alphabet is worth nothing to them.
#include "compute/instrument/text_marks/text_marks.h"
#include "platform/platform.h"

#include "../language_report.h"
#include "../treebank_report.h"

#define FAMILIES_PLACE platform_place_g_program_owner
#define FAMILIES_ARMS 2u
#define FAMILIES_RANKS 64u
#define FAMILIES_BARE_RANKS 26u
// the least share of Latin letters in a text that the second reading takes, in hundredths
#define FAMILIES_LATIN_LEAST 80u
#define FAMILIES_TEXTS_LEAST 8u
#define FAMILIES_LANGUAGES_LEAST 6u
// how many wrong languages, joins and characters of the tree the report prints
#define FAMILIES_WRONG_MOST 8u
#define FAMILIES_JOINS_MOST 10u
#define FAMILIES_TREE_MOST 200u
#define FAMILIES_TREE_ROOM 4096u

typedef struct
{
    const char *label;
    unsigned int ranks;
    int bare;
} FamiliesReading;

static const FamiliesReading s_readings[FAMILIES_ARMS] = {
    {"every character it actually uses", FAMILIES_RANKS, 0},
    {"the same twenty six bare characters", FAMILIES_BARE_RANKS, 1}};

// The mean of each language with two texts or more, and the score of them. `misses` are the rows of the languages that
// are not nearest to a relative. `row_count` is 0 where too few languages have a mean
typedef struct
{
    double *means;
    LanguageFamilyRow rows[CLUSTERING_MOST];
    unsigned int misses[CLUSTERING_MOST];
    unsigned int row_count;
    LanguageFamilyScore score;
} FamiliesArm;

// the texts at 4 bytes a symbol, the ranks of one, and a square for each
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

static LanguageFamilyCfg families_field(const FamiliesArm *arm, const FamiliesReading *reading)
{
    return (LanguageFamilyCfg){
        .rows = arm->rows, .row_count = arm->row_count, .width = reading->ranks * reading->ranks};
}

// The square of each text that the reading takes into `webs`, with a row for each into `rows`. The count of the rows,
// or -1 where the pool cannot meet a cell
static int families_webs(const TextCorpus *corpus, const FamiliesReading *reading, double *webs, SymbolWebRow *rows)
{
    const unsigned long long width = (unsigned long long)reading->ranks * reading->ranks;
    // the cell goes back at the end of this call: the temporary tier
    unsigned int *const bare = (unsigned int *)platform_cell_taken(TEXT_CORPUS_CAP * EMBED_SIZEOF(unsigned int),
                                                                   FAMILIES_PLACE, PLATFORM_TIER_TEMPORARY);
    int kept = (bare != EMBED_NULL) ? 0 : -1;
    for (unsigned int at = 0u; (kept >= 0) && (at < corpus->text_count); at += 1u)
    {
        const TextCorpusText *const text = &corpus->texts[at];
        unsigned int letters = 0u;
        const unsigned int latin = reading->bare ? text_marks_latin(text->symbols, text->count, &letters) : 0u;
        if (reading->bare && ((letters == 0u) || (((unsigned long long)latin * 100ULL) <
                                                  ((unsigned long long)letters * FAMILIES_LATIN_LEAST))))
        {
            continue;
        }
        const unsigned int count = reading->bare ? text_marks_bare(text->symbols, text->count, bare) : text->count;
        double *const web = &webs[(unsigned long long)kept * width];
        const int made =
            language_report_web(reading->bare ? bare : text->symbols, count, reading->ranks, FAMILIES_PLACE, web);
        if (made == LANGUAGE_WEB_MADE)
        {
            rows[kept] = (SymbolWebRow){.values = web, .label = text->language};
            kept += 1;
        }
        kept = (made == LANGUAGE_WEB_NO_ROOM) ? -1 : kept;
    }
    platform_cell_released(bare, FAMILIES_PLACE);
    return kept;
}

// The means and the score of one reading. 1, or 0 where the pool cannot meet a cell
static int families_arm_made(const TextCorpus *corpus, const FamiliesReading *reading, FamiliesArm *arm)
{
    const unsigned int width = reading->ranks * reading->ranks;
    unsigned int held[CLUSTERING_MOST];
    // The means last to the end of the program, for the tree: the persistent tier
    arm->means = (double *)platform_cell_cleared((unsigned long long)corpus->language_count * width,
                                                 EMBED_SIZEOF(double), FAMILIES_PLACE, PLATFORM_TIER_PERSISTENT);
    // the two cells go back at the end of this call: the temporary tier
    double *const webs = (double *)platform_cell_cleared((unsigned long long)corpus->text_count * width,
                                                         EMBED_SIZEOF(double), FAMILIES_PLACE, PLATFORM_TIER_TEMPORARY);
    SymbolWebRow *const rows = (SymbolWebRow *)platform_cell_cleared(corpus->text_count, EMBED_SIZEOF(SymbolWebRow),
                                                                     FAMILIES_PLACE, PLATFORM_TIER_TEMPORARY);
    const int made = ((arm->means != EMBED_NULL) && (webs != EMBED_NULL) && (rows != EMBED_NULL))
                         ? families_webs(corpus, reading, webs, rows)
                         : -1;
    if (made >= 0)
    {
        // Explicit cast of a count that is not negative here
        symbol_web_means(&(SymbolWebMeansCfg){.rows = rows,
                                              .row_count = (unsigned int)made,
                                              .label_count = corpus->language_count,
                                              .width = width,
                                              .means = arm->means,
                                              .held = held});
        for (unsigned int at = 0u; at < corpus->language_count; at += 1u)
        {
            if (held[at] >= 2u)
            {
                arm->rows[arm->row_count] = (LanguageFamilyRow){.name = corpus->languages[at].name,
                                                                .values = &arm->means[(unsigned long long)at * width]};
                arm->row_count += 1u;
            }
        }
        arm->row_count = (arm->row_count < FAMILIES_LANGUAGES_LEAST) ? 0u : arm->row_count;
        const LanguageFamilyCfg field = families_field(arm, reading);
        arm->score = language_family_score(&field, LANGUAGE_FAMILY_EVERY, arm->misses);
    }
    platform_cell_released(rows, FAMILIES_PLACE);
    platform_cell_released(webs, FAMILIES_PLACE);
    return made >= 0;
}

static void families_wrong_put(VerbaLinea *line, const FamiliesArm *arm, const FamiliesReading *reading)
{
    const LanguageFamilyCfg field = families_field(arm, reading);
    if (arm->score.miss_count == 0u)
    {
        return;
    }
    mmgr_line_put(line, "\n  where ");
    mmgr_line_put(line, reading->label);
    mmgr_line_put(line, " goes wrong\n");
    for (unsigned int at = 0u; (at < arm->score.miss_count) && (at < FAMILIES_WRONG_MOST); at += 1u)
    {
        const char *const nearest = arm->rows[language_family_nearest(&field, arm->misses[at])].name;
        const char *const family = language_family_of(nearest, LANGUAGE_FAMILY_EVERY);
        mmgr_line_put(line, "    ");
        language_report_name(line, arm->rows[arm->misses[at]].name, 14u);
        mmgr_line_put(line, "went to ");
        language_report_name(line, nearest, 14u);
        mmgr_line_put(line, "which is ");
        mmgr_line_put(line, (family != EMBED_NULL) ? family : "unknown");
        mmgr_line_ch(line, '\n');
    }
}

// the names of a join in the order of the rows, as the languages have it
static void families_join_put(VerbaLinea *line, const ClusteringJoin *join, const char *const *names,
                              unsigned int count)
{
    const char *between = "  ";
    mmgr_line_put(line, "    ");
    mmgr_line_fixed(line, join->height, 5u, 0u, EMBED_FALSE);
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        int member = 0;
        for (unsigned int at = 0u; at < join->count; at += 1u)
        {
            member = member || (join->members[at] == row);
        }
        if (member)
        {
            mmgr_line_put(line, between);
            mmgr_line_put(line, names[row]);
            between = " ";
        }
    }
    mmgr_line_ch(line, '\n');
}

// The tree of the languages by the first reading. 1, or 0 where the pool cannot meet a cell
static int families_tree_put(VerbaLinea *line, const FamiliesArm *arm, const FamiliesReading *reading)
{
    const LanguageFamilyCfg field = families_field(arm, reading);
    const unsigned int count = arm->row_count;
    const char *names[CLUSTERING_MOST];
    char tree[FAMILIES_TREE_ROOM];
    // both cells go back at the end of this call: the temporary tier
    double *const apart = (double *)platform_cell_cleared((unsigned long long)count * count, EMBED_SIZEOF(double),
                                                          FAMILIES_PLACE, PLATFORM_TIER_TEMPORARY);
    ClusteringJoin *const joins = (ClusteringJoin *)platform_cell_cleared(count, EMBED_SIZEOF(ClusteringJoin),
                                                                          FAMILIES_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = (apart != EMBED_NULL) && (joins != EMBED_NULL);
    for (unsigned int one = 0u; ok && (one < count); one += 1u)
    {
        names[one] = arm->rows[one].name;
        for (unsigned int other = 0u; other < count; other += 1u)
        {
            apart[(one * count) + other] = language_report_apart(&field, one, other);
        }
    }
    ok = ok && clustering_joined(apart, count, joins);
    if (ok)
    {
        mmgr_line_put(line, "\n  the first groupings made, closest pair first\n");
        for (unsigned int join = 0u; ((join + 1u) < count) && (join < FAMILIES_JOINS_MOST); join += 1u)
        {
            families_join_put(line, &joins[join], names, count);
        }
        mmgr_line_put(line, "\n  cophenetic correlation ");
        mmgr_line_fixed(line, clustering_cophenetic(apart, count, joins), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(line, " over ");
        mmgr_line_decimal(line, count, 1u);
        mmgr_line_put(line, " languages\n"
                            "  a low value means the tree is imposing structure the distances do not carry\n\n  ");
        VerbaLinea words = mmgr_line_over(tree, FAMILIES_TREE_ROOM);
        treebank_brackets_put(&words, names, joins, count - 2u);
        (void)mmgr_line_finish(&words);
        (void)mmgr_line_put_max(line, tree, FAMILIES_TREE_MOST);
        mmgr_line_ch(line, '\n');
    }
    platform_cell_released(joins, FAMILIES_PLACE);
    platform_cell_released(apart, FAMILIES_PLACE);
    return ok;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    TextCorpus corpus;
    FamiliesArm arms[FAMILIES_ARMS] = {{0}};
    if (!text_corpus_read(&(TextCorpusCfg){.folder = folder,
                                           .prefix = "lang_",
                                           .numbered = 1,
                                           .cap = TEXT_CORPUS_CAP,
                                           .least = TEXT_CORPUS_LEAST,
                                           .skip = TEXT_CORPUS_SKIP,
                                           .place = FAMILIES_PLACE,
                                           .corpus = &corpus}))
    {
        mmgr_line_put(line, "  no corpora at ");
        mmgr_line_put(line, folder);
        mmgr_line_ch(line, '\n');
        return 1;
    }
    if ((corpus.text_count < FAMILIES_TEXTS_LEAST) || (corpus.language_count > CLUSTERING_MOST))
    {
        mmgr_line_put(line, "  only ");
        mmgr_line_decimal(line, corpus.text_count, 1u);
        mmgr_line_put(line, " texts are long enough\n");
        return 1;
    }
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, corpus.text_count, 1u);
    mmgr_line_put(line, " texts over ");
    mmgr_line_decimal(line, corpus.language_count, 1u);
    mmgr_line_put(line, " languages\n\n  ");
    language_report_name(line, "reading", 34u);
    language_report_name(line, "characters", 9u);
    language_report_name(line, "found", 14u);
    mmgr_line_put(line, "share\n");
    int ok = 1;
    for (unsigned int at = 0u; ok && (at < FAMILIES_ARMS); at += 1u)
    {
        ok = families_arm_made(&corpus, &s_readings[at], &arms[at]);
        mmgr_line_put(line, "  ");
        language_report_name(line, s_readings[at].label, 34u);
        language_report_count(line, s_readings[at].ranks, 9u);
        if (arms[at].row_count == 0u)
        {
            mmgr_line_put(line, "too few languages loaded\n");
            continue;
        }
        language_report_share(line, arms[at].score.right, arms[at].score.scored, 14u);
    }
    for (unsigned int at = 0u; ok && (at < FAMILIES_ARMS); at += 1u)
    {
        families_wrong_put(line, &arms[at], &s_readings[at]);
    }
    ok = ok && ((arms[0].row_count == 0u) || families_tree_put(line, &arms[0], &s_readings[0]));
    if (!ok)
    {
        mmgr_line_put(line, "  the pool cannot hold the measurement\n");
        return 1;
    }
    return 0;
}
