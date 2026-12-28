// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-010
//
// The languages in groups by how open each place of a sentence is, for Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh cluster_profiles [corpora]
//
// The measurement by place gives one curve for each language, and an eye compared them. An eye is where this work goes
// wrong. A curve that looks like its neighbor is an impression until something counts it.
//
// clustering.h counts it. The two closest languages join, then the two closest groups, until one stays. The order of
// the joins is the tree, and the distances are its heights.
//
// There are two matrices, as there are two questions. The profiles as they are say which languages are open at one
// level, and the counts for each word mostly said that. Each profile over its own mean takes the level out and leaves
// the shape. That asks whether the first places are a signature apart from how open the language is.
//
// The program prints the family and the type beside the trees, as a tree against itself alone shows nothing. One join
// changes the shape of everything above it, and the heights show a join that only just won.
#include "../language_report.h"
#include "../treebank_report.h"

#define PROFILES_PLACE platform_place_g_program_owner
// the places from the start of a sentence
#define PROFILES_PLACES 10u

// the numbers of one whole treebank, its texts and their sort
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30u;
}

// The mean count of readings of the words at each place into `profile`. 1, or 0 where the pool cannot meet a cell
static int profiles_measured(const Treebank *treebank, double *profile)
{
    // the cell goes back at the end of this call: the temporary tier
    unsigned int *const readings_of = (unsigned int *)platform_cell_cleared(
        treebank->form_count, EMBED_SIZEOF(unsigned int), PROFILES_PLACE, PLATFORM_TIER_TEMPORARY);
    const int ok = (readings_of != EMBED_NULL) &&
                   treebank_distinct(&(TreebankDistinctCfg){.keys = treebank->folded,
                                                            .values = treebank->readings,
                                                            .count = treebank->word_count,
                                                            .key_count = treebank->form_count,
                                                            .distinct = readings_of,
                                                            .place = PROFILES_PLACE});
    for (unsigned int place = 0u; ok && (place < PROFILES_PLACES); place += 1u)
    {
        unsigned long long sum = 0ULL;
        unsigned int held = 0u;
        for (unsigned int sentence = 0u; sentence < treebank->sentence_count; sentence += 1u)
        {
            const unsigned int word = treebank->starts[sentence] + place;
            const int inside = word < treebank->starts[sentence + 1u];
            sum += inside ? readings_of[treebank->folded[word]] : 0u;
            held += inside ? 1u : 0u;
        }
        profile[place] = (double)sum / (double)held;
    }
    platform_cell_released(readings_of, PROFILES_PLACE);
    return ok;
}

int program_main(int argc, char **argv)
{
    const char *const folder = (argc > 1) ? argv[1] : "build/corpora";
    VerbaLinea *const line = platform_line_out();
    double level[TREEBANK_LANGUAGES * PROFILES_PLACES];
    double shape[TREEBANK_LANGUAGES * PROFILES_PLACES];
    const char *names[TREEBANK_LANGUAGES];
    unsigned int count = 0u;
    mmgr_line_put(line, "  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, "family", 26u);
    language_report_name(line, "type", 22u);
    mmgr_line_put(line, "profile\n");
    for (unsigned int language = 0u; language < TREEBANK_LANGUAGES; language += 1u)
    {
        const TreebankLanguage *const one = treebank_language(language);
        double *const profile = &level[count * PROFILES_PLACES];
        Treebank treebank;
        const int read = treebank_language_read(folder, language, 0u, PROFILES_PLACE, &treebank);
        const int kept = (read > 0) && (treebank.word_count >= TREEBANK_WORDS_LEAST);
        const int ok = (read >= 0) && (!kept || profiles_measured(&treebank, profile));
        if (read > 0)
        {
            treebank_released(&treebank);
        }
        if (!ok)
        {
            mmgr_line_put(line, "  a treebank did not read, or the pool cannot hold it\n");
            return 1;
        }
        if (!kept)
        {
            continue;
        }
        double mean = 0.0;
        mmgr_line_put(line, "  ");
        language_report_name(line, one->language, 12u);
        language_report_name(line, one->family, 26u);
        language_report_name(line, one->morphology, 22u);
        for (unsigned int place = 0u; place < PROFILES_PLACES; place += 1u)
        {
            mmgr_line_put(line, (place != 0u) ? " " : "");
            mmgr_line_fixed(line, profile[place], 2u, 0u, EMBED_FALSE);
            mean += profile[place] / (double)PROFILES_PLACES;
        }
        mmgr_line_ch(line, '\n');
        for (unsigned int place = 0u; place < PROFILES_PLACES; place += 1u)
        {
            shape[(count * PROFILES_PLACES) + place] = profile[place] / mean;
        }
        names[count] = one->language;
        count += 1u;
    }
    TreebankTreeCfg tree = {.line = line,
                            .title = "as measured, which groups by how ambiguous the language is",
                            .names = names,
                            .values = level,
                            .count = count,
                            .width = PROFILES_PLACES,
                            .place = PROFILES_PLACE};
    int ok = treebank_tree_put(&tree);
    tree.title = "each profile over its own average, which groups by shape alone";
    tree.values = shape;
    ok = ok && treebank_tree_put(&tree);
    if (!ok)
    {
        mmgr_line_put(line, "  too few languages for a tree, or the pool cannot hold it\n");
        return 1;
    }
    mmgr_line_put(line, "\n  average linkage over ");
    mmgr_line_decimal(line, PROFILES_PLACES, 1u);
    mmgr_line_put(line, " places, ");
    mmgr_line_decimal(line, count, 1u);
    mmgr_line_put(line, " languages\n");
    return 0;
}
