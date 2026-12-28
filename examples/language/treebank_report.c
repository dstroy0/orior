// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// treebank_report.c: the table of the languages, and the report of a tree
#include "treebank_report.h"
#include "compute/instrument/clustering/clustering.h"
#include "compute/instrument/symbol_web/symbol_web.h"
#include "compute/instrument/text_corpus/text_corpus.h"

#include "language_report.h"

// the columns of a cell of the matrix, and the most characters of a name over it
#define TREEBANK_CELL 8u
#define TREEBANK_CELL_NAME 7u

static const TreebankLanguage s_languages[TREEBANK_LANGUAGES] = {
    {"croatian", "Slavic, names only", "", ""},
    {"danish", "Germanic, names only", "", ""},
    {"dutch", "Germanic, names only", "", ""},
    {"english", "Germanic, names only", "fusional, little left", "Indo-European, Germanic"},
    {"estonian", "Uralic, names only", "agglutinative", "Uralic, Finnic"},
    {"finnish", "Uralic, names only", "agglutinative", "Uralic, Finnic"},
    {"german", "Germanic, every noun", "fusional", "Indo-European, Germanic"},
    {"hungarian", "Uralic, names only", "agglutinative", "Uralic, Ugric"},
    {"icelandic", "Germanic, names, four cases", "", ""},
    {"latvian", "Baltic, names only", "", ""},
    {"polish", "Slavic, names only", "fusional", "Indo-European, Slavic"},
    {"romanian", "Romance, names only", "", ""},
    {"russian", "Slavic, names only", "", ""},
    {"slovak", "Slavic, names only", "", ""},
    {"spanish", "Romance, names only", "", ""},
    {"swedish", "Germanic, names only", "", ""},
    {"turkish", "Turkic, names only", "agglutinative", "Turkic"},
    {"ukrainian", "Slavic, names only", "", ""},
    {"vietnamese", "Austroasiatic, names only", "isolating", "Austroasiatic"},
};

const TreebankLanguage *treebank_language(unsigned int language)
{
    return &s_languages[language];
}

int treebank_language_read(const char *folder, unsigned int language, unsigned int cap, unsigned int place,
                           Treebank *treebank)
{
    char path[TEXT_CORPUS_PATH];
    unsigned long long size = 0ULL;
    VerbaLinea line = mmgr_line_over(path, TEXT_CORPUS_PATH);
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, "/ud_");
    mmgr_line_put(&line, s_languages[language].language);
    mmgr_line_put(&line, ".conllu");
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    if (!formed || !platform_file_size(path, &size))
    {
        return formed ? 0 : -1;
    }
    return treebank_read(&(TreebankCfg){.path = path, .cap = cap, .place = place, .treebank = treebank}) ? 1 : -1;
}

static void treebank_matrix_put(const TreebankTreeCfg *args, const double *apart)
{
    VerbaLinea *const line = args->line;
    mmgr_line_put(line, "  ");
    mmgr_line_put_columns(line, "", 12u);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        char name[TREEBANK_CELL_NAME + 1u];
        VerbaLinea cut = mmgr_line_over(name, EMBED_SIZEOF(name));
        (void)mmgr_line_put_max(&cut, args->names[at], TREEBANK_CELL_NAME);
        (void)mmgr_line_finish(&cut);
        mmgr_line_put_right(line, name, TREEBANK_CELL);
    }
    mmgr_line_ch(line, '\n');
    for (unsigned int one = 0u; one < args->count; one += 1u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, args->names[one], 12u);
        for (unsigned int other = 0u; other < args->count; other += 1u)
        {
            mmgr_line_fixed(line, apart[(one * args->count) + other], 3u, TREEBANK_CELL, EMBED_FALSE);
        }
        mmgr_line_ch(line, '\n');
    }
}

// The tree from the join `join` down, as brackets in brackets. The depth is that of the tree, below CLUSTERING_MOST
static void treebank_brackets_put(const TreebankTreeCfg *args, const ClusteringJoin *joins, unsigned int join)
{
    const ClusteringJoin *const one = &joins[join];
    const unsigned int sides[2] = {one->left, one->right};
    const unsigned int items[2] = {one->members[0], one->members[one->left_count]};
    mmgr_line_ch(args->line, '(');
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        if (sides[side] == CLUSTERING_ITEM)
        {
            mmgr_line_put(args->line, args->names[items[side]]);
        }
        else
        {
            treebank_brackets_put(args, joins, sides[side]);
        }
        mmgr_line_put(args->line, (side == 0u) ? ", " : ")");
    }
}

static void treebank_joins_put(const TreebankTreeCfg *args, const double *apart, const ClusteringJoin *joins)
{
    VerbaLinea *const line = args->line;
    mmgr_line_put(line, "\n  ");
    language_report_name(line, "height", 9u);
    mmgr_line_put(line, "joined\n");
    for (unsigned int join = 0u; (join + 1u) < args->count; join += 1u)
    {
        mmgr_line_put(line, "  ");
        language_report_number(line, joins[join].height, 4u, 9u);
        mmgr_line_put(line, " (");
        for (unsigned int at = 0u; at < joins[join].count; at += 1u)
        {
            mmgr_line_put(line, (at == 0u) ? "" : ((at == joins[join].left_count) ? ") with (" : " "));
            mmgr_line_put(line, args->names[joins[join].members[at]]);
        }
        mmgr_line_put(line, ")\n");
    }
    mmgr_line_put(line, "\n  ");
    treebank_brackets_put(args, joins, args->count - 2u);
    mmgr_line_put(line, "\n\n  cophenetic correlation ");
    mmgr_line_fixed(line, clustering_cophenetic(apart, args->count, joins), 4u, 0u, EMBED_FALSE);
    mmgr_line_put(line, ", over ");
    mmgr_line_decimal(line, (args->count * (args->count - 1u)) / 2u, 1u);
    mmgr_line_put(line, " pairs\n");
}

int treebank_tree_put(const TreebankTreeCfg *args)
{
    if (args->count < 2u)
    {
        return 0;
    }
    // both cells go back at the end of this call: the temporary tier
    double *const apart = (double *)platform_cell_cleared((unsigned long long)args->count * args->count,
                                                          EMBED_SIZEOF(double), args->place, PLATFORM_TIER_TEMPORARY);
    ClusteringJoin *const joins = (ClusteringJoin *)platform_cell_cleared(args->count, EMBED_SIZEOF(ClusteringJoin),
                                                                          args->place, PLATFORM_TIER_TEMPORARY);
    int ok = (apart != EMBED_NULL) && (joins != EMBED_NULL);
    for (unsigned int one = 0u; ok && (one < args->count); one += 1u)
    {
        for (unsigned int other = 0u; other < args->count; other += 1u)
        {
            apart[(one * args->count) + other] =
                symbol_web_distance(&args->values[(unsigned long long)one * args->width],
                                    &args->values[(unsigned long long)other * args->width], args->width);
        }
    }
    ok = ok && clustering_joined(apart, args->count, joins);
    if (ok)
    {
        mmgr_line_put(args->line, "\n  ");
        mmgr_line_put(args->line, args->title);
        mmgr_line_ch(args->line, '\n');
        treebank_matrix_put(args, apart);
        treebank_joins_put(args, apart, joins);
    }
    platform_cell_released(joins, args->place);
    platform_cell_released(apart, args->place);
    return ok;
}
