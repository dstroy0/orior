// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: LNG-4-009
//
// Can a group gate the branch on case, or does it need a table? For Section 4.13 of theory/workbooks/orior.
//
//   Usage:  examples/language/build_language.sh case_or_splitting [corpora]   (writes build/case_branch.csv)
//           examples/language/build_language.sh cluster_branch
//
// A branch that pays in some languages and not in others needs a gate, and the gate has two shapes. A table has one row
// for each language and costs a search. A test of a group has one row for each group and costs less. It works only if
// the languages fall into groups.
//
// The question is whether they do. The program joins the languages on what the branch costs, on what it buys, and on
// how much was open for it to work on. The two closest join, then the two closest groups, until one stays. The
// cophenetic correlation says whether that tree follows the distances. A low one says that there are no groups, and the
// gate must be a table.
//
// The three numbers come to one level first. The vocabulary grows by ten percent and the branch buys nine hundredths.
// As they are, the larger number would decide everything.
//
// The program checks the families apart from the tree, as the proposal was a gate by family. If a family were a group,
// its spread would be small against the spread of all. That comparison needs no tree.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/clustering/clustering.h"
#include "memoria_operor/memoria_operor.h"

#include "../language_report.h"
#include "../treebank_report.h"

#define BRANCH_PLACE platform_place_g_program_owner
#define BRANCH_TABLE "build/case_branch.csv"
#define BRANCH_FIELDS 7u
#define BRANCH_NAME 32u
#define BRANCH_VALUES 3u
// the place of the last of the values: what the branch buys
#define BRANCH_BUYS 2u

// a language: its name, its family, and the growth of the vocabulary, the readings with no case and what case buys
typedef struct
{
    char name[BRANCH_NAME];
    char family[BRANCH_NAME];
    double values[BRANCH_VALUES];
} BranchRow;

// the families: a row of its first member, and the members
typedef struct
{
    unsigned int first;
    unsigned int count;
} BranchFamily;

// a field of a line copied into `out`, with room for BRANCH_NAME bytes. 1, or 0 where it does not fit
static int branch_name(const char *field, embed_word length, char *out)
{
    if (length >= BRANCH_NAME)
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = BRANCH_NAME, .val = 0u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = field, .bytes = length);
    return 1;
}

// One line of the table into `row`. 1, or 0 where it has another count of fields
static int branch_line(const char *line, embed_word length, BranchRow *row)
{
    // the fields of the three values: keys_up, folded and survival
    static const unsigned int places[BRANCH_VALUES] = {2u, 3u, 6u};
    embed_word at = 0u;
    for (unsigned int field = 0u; field < BRANCH_FIELDS; field += 1u)
    {
        const char *const comma = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = &line[at], .cap = length - at,
                                             .byte = ',');
        const int last = field == (BRANCH_FIELDS - 1u);
        if ((comma == EMBED_NULL) != last)
        {
            return 0;
        }
        const embed_word end = last ? length : (embed_word)(comma - line);
        if ((field < 2u) && !branch_name(&line[at], end - at, (field == 0u) ? row->name : row->family))
        {
            return 0;
        }
        for (unsigned int value = 0u; value < BRANCH_VALUES; value += 1u)
        {
            if (places[value] == field)
            {
                // a comma or the end of the line ends each number, and so the read stops inside the text
                row->values[value] = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = &line[at]);
            }
        }
        at = end + 1u;
    }
    return 1;
}

static int branch_name_order(const void *left, const void *right)
{
    const embed_iword differs = EMBED_CALL(memor.cmp, MemoriaCfg, .src = ((const BranchRow *)left)->name,
                                           .other = ((const BranchRow *)right)->name, .bytes = BRANCH_NAME);
    return (differs == 0) ? 0 : ((differs < 0) ? -1 : 1);
}

// The table into the rows, in the order of the names. The count of them, or 0 where the table does not read
static unsigned int branch_read(BranchRow *rows)
{
    unsigned long long size = 0ULL;
    const unsigned char *const file = platform_file_mapped(BRANCH_TABLE, &size);
    if (file == EMBED_NULL)
    {
        return 0u;
    }
    BranchRow spare[TREEBANK_LANGUAGES];
    unsigned int count = 0u;
    unsigned int lines = 0u;
    for (unsigned long long at = 0ULL; at < size;)
    {
        const char *const line = (const char *)&file[at];
        const char *const end = (const char *)EMBED_CALL(memor.chr, MemoriaCfg, .src = line,
                                                         .bytes = (embed_word)(size - at), .val = (embed_u8)'\n');
        const unsigned long long length = (end != EMBED_NULL) ? (unsigned long long)(end - line) : (size - at);
        // the first line holds the names of the fields
        if ((lines != 0u) && (count < TREEBANK_LANGUAGES) && branch_line(line, (embed_word)length, &rows[count]))
        {
            count += 1u;
        }
        lines += 1u;
        at += length + 1ULL;
    }
    platform_file_unmapped(file, size);
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = rows, .bytes = EMBED_SIZEOF(BranchRow), .scratch = spare,
                     .count = (embed_word)count, .order = branch_name_order);
    return count;
}

static int branch_same_family(const BranchRow *one, const BranchRow *other)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->family, .other = other->family, .bytes = BRANCH_NAME) == 0;
}

// the largest family first. The sort keeps the order of two as large, which is that of their first members
static int branch_family_order(const void *left, const void *right)
{
    const unsigned int one = ((const BranchFamily *)left)->count;
    const unsigned int other = ((const BranchFamily *)right)->count;
    return (one == other) ? 0 : ((one > other) ? -1 : 1);
}

// the least and the greatest of what the branch buys, in one family or in all
static void branch_bounds(const BranchRow *rows, unsigned int count, const BranchRow *family, double *least,
                          double *greatest)
{
    int held = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((family != EMBED_NULL) && !branch_same_family(family, &rows[at]))
        {
            continue;
        }
        const double buys = rows[at].values[BRANCH_BUYS];
        *least = (!held || (buys < *least)) ? buys : *least;
        *greatest = (!held || (buys > *greatest)) ? buys : *greatest;
        held = 1;
    }
}

static void branch_families_put(VerbaLinea *line, const BranchRow *rows, unsigned int count)
{
    BranchFamily families[TREEBANK_LANGUAGES];
    BranchFamily spare[TREEBANK_LANGUAGES];
    unsigned int held = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        unsigned int family = 0u;
        while ((family < held) && !branch_same_family(&rows[families[family].first], &rows[at]))
        {
            family += 1u;
        }
        if (family == held)
        {
            families[held] = (BranchFamily){.first = at};
            held += 1u;
        }
        families[family].count += 1u;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = families, .bytes = EMBED_SIZEOF(BranchFamily), .scratch = spare,
                     .count = (embed_word)held, .order = branch_family_order);
    double least = 0.0;
    double greatest = 0.0;
    branch_bounds(rows, count, EMBED_NULL, &least, &greatest);
    const double whole = greatest - least;
    mmgr_line_put(line, "\n  is the family the group\n  ");
    language_report_name(line, "family", 16u);
    language_report_name(line, "members", 7u);
    language_report_name(line, "lowest", 11u);
    language_report_name(line, "highest", 11u);
    mmgr_line_put(line, "share of the whole spread\n");
    for (unsigned int family = 0u; family < held; family += 1u)
    {
        if (families[family].count < 2u)
        {
            continue;
        }
        const BranchRow *const first = &rows[families[family].first];
        branch_bounds(rows, count, first, &least, &greatest);
        mmgr_line_put(line, "  ");
        language_report_name(line, first->family, 16u);
        language_report_count(line, families[family].count, 7u);
        language_report_number(line, least, 4u, 11u);
        mmgr_line_ch(line, ' ');
        language_report_number(line, greatest, 4u, 11u);
        mmgr_line_ch(line, ' ');
        mmgr_line_fixed(line, (greatest - least) / whole, 2u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
    }
    mmgr_line_put(line, "\n  a family that grouped the languages would take a small share of the\n"
                        "  whole spread. A share near one means the family holds both ends of it\n");
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    BranchRow rows[TREEBANK_LANGUAGES];
    const unsigned int count = branch_read(rows);
    if (count == 0u)
    {
        mmgr_line_put(line, "run case_or_splitting first, it writes " BRANCH_TABLE "\n");
        return 1;
    }
    mmgr_line_put(line, "  ");
    language_report_name(line, "language", 12u);
    language_report_name(line, "family", 16u);
    language_report_name(line, "keys up", 11u);
    language_report_name(line, "left over", 11u);
    mmgr_line_put(line, "what it buys\n");
    const char *names[TREEBANK_LANGUAGES];
    double values[TREEBANK_LANGUAGES * BRANCH_VALUES];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(line, "  ");
        language_report_name(line, rows[at].name, 12u);
        language_report_name(line, rows[at].family, 16u);
        language_report_number(line, rows[at].values[0], 1u, 11u);
        mmgr_line_ch(line, ' ');
        language_report_number(line, rows[at].values[1], 4u, 11u);
        mmgr_line_ch(line, ' ');
        mmgr_line_fixed(line, rows[at].values[BRANCH_BUYS], 4u, 0u, EMBED_FALSE);
        mmgr_line_ch(line, '\n');
        names[at] = rows[at].name;
        for (unsigned int value = 0u; value < BRANCH_VALUES; value += 1u)
        {
            values[(at * BRANCH_VALUES) + value] = rows[at].values[value];
        }
    }
    branch_families_put(line, rows, count);
    clustering_standardized(values, count, BRANCH_VALUES);
    if (!treebank_tree_put(&(TreebankTreeCfg){
            .line = line,
            .title = "on what the branch costs, what was left over, and what it buys",
            .names = names,
            .values = values,
            .count = count,
            .width = BRANCH_VALUES,
            .place = BRANCH_PLACE}))
    {
        mmgr_line_put(line, "  too few languages for a tree, or the pool cannot hold it\n");
        return 1;
    }
    return 0;
}
