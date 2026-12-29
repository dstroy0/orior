// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
//
// How many of the deposits of a folder the exact reading takes, and which test stops each of the others.
//
//   Usage:  utils/maint/analysis/build_analysis.sh crystal_gate_census [--cache FOLDER] [--families FILE]
//
// The exact reading gives one answer for four tests, and the programs on it go on to the next deposit. A median over
// what stays does not say how much went. This count goes beside such a median.
//
// The four tests are not one fault. A deposit with no cell lacks a part. A cell with no right angles is a good deposit,
// and this repository does not take it. A folder of minerals can lose most of its deposits to that second one.
//
// The program changes no file and fetches none. FILE is the list that the fetch wrote, with a number of a deposit and
// its family on each line.
#include "cellularum_laboro/cellularum_laboro.h"
#include "compute/instrument/crystal_deposit/crystal_deposit.h"
#include "memoria_operor/memoria_operor.h"

#include "../survey_files.h"

#define CENSUS_FOLDER "build/cod"
#define CENSUS_FAMILIES "build/cod/families.tsv"
#define CENSUS_TESTS 5u
#define CENSUS_ID 32u
#define CENSUS_GROUPS 256u

// the tests in the order of the report
static const CrystalGate s_order[CENSUS_TESTS] = {CRYSTAL_GATE_PASSED, CRYSTAL_GATE_NOT_RIGHT, CRYSTAL_GATE_NO_CELL,
                                                  CRYSTAL_GATE_NO_SITES, CRYSTAL_GATE_NOT_DECIMAL};
static const char *const s_names[CENSUS_TESTS] = {"admitted", "no cell published", "cell not right angled",
                                                  "no atom sites", "coordinate not plain decimal"};

// a deposit and its family, each with zeros past its end, and the line that they came from
typedef struct
{
    char id[CENSUS_ID];
    char family[CENSUS_ID];
    unsigned int row;
} CensusMember;

typedef struct
{
    CensusMember *members;
    unsigned int count;
} CensusFamilies;

typedef struct
{
    char name[CENSUS_ID];
    unsigned int total;
    unsigned int passed;
} CensusGroup;

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

static int census_member_order(const void *left, const void *right)
{
    const CensusMember *const one = (const CensusMember *)left;
    const CensusMember *const other = (const CensusMember *)right;
    const int ids = EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->id, .other = other->id, .bytes = CENSUS_ID);
    return (ids != 0) ? ids : ((one->row < other->row) ? -1 : ((one->row > other->row) ? 1 : 0));
}

// the largest family first. The families are in the order that they came, and the sort keeps it for two equal ones
static int census_group_order(const void *left, const void *right)
{
    const CensusGroup *const one = (const CensusGroup *)left;
    const CensusGroup *const other = (const CensusGroup *)right;
    return (one->total > other->total) ? -1 : ((one->total < other->total) ? 1 : 0);
}

// a field of a line into a row of `room` bytes. 0 where it does not fit
static int census_field(const char *text, embed_word length, char *out)
{
    if (length >= CENSUS_ID)
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = CENSUS_ID, .val = 0u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = text, .bytes = length);
    return 1;
}

// The lines of the list with a deposit and a family, counted, and kept where there are `members`. A line from # on has
// none. 0 where a field does not fit
static int census_lines(const char *text, unsigned long long size, CensusFamilies *families)
{
    unsigned long long at = 0ULL;
    int ok = 1;
    families->count = 0u;
    while (ok && (at < size))
    {
        const char *const line = &text[at];
        const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line,
                                             .cap = (embed_word)(size - at), .other = "\r\n", .other_cap = 3u);
        const embed_word id =
            EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = line, .cap = length, .other = "\t", .other_cap = 2u);
        if ((length != 0u) && (line[0] != '#') && (id < length))
        {
            const char *const next = &line[id + 1u];
            const embed_word family = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = next, .cap = length - id - 1u,
                                                 .other = "\t", .other_cap = 2u);
            if (families->members != EMBED_NULL)
            {
                CensusMember *const member = &families->members[families->count];
                member->row = families->count;
                ok = census_field(line, id, member->id) && census_field(next, family, member->family);
            }
            families->count += 1u;
        }
        at += (unsigned long long)length + 1ULL;
    }
    return ok;
}

// The families of a list, in the order of their deposits. A list that is not there gives none. 0 where it does not read
static int census_families(const char *path, CensusFamilies *families)
{
    unsigned long long size = 0ULL;
    *families = (CensusFamilies){0};
    const unsigned char *const bytes = platform_file_mapped(path, &size);
    if (bytes == EMBED_NULL)
    {
        return 1;
    }
    // Explicit cast of the bytes of the file to its text
    const char *const text = (const char *)bytes;
    int ok = census_lines(text, size, families);
    const unsigned long long room = ((unsigned long long)families->count + 1ULL) * EMBED_SIZEOF(CensusMember);
    CensusMember *const spare = (CensusMember *)platform_cell_taken(room, SURVEY_PLACE, PLATFORM_TIER_TEMPORARY);
    // the members stay for the whole survey: the persistent tier
    families->members = (CensusMember *)platform_cell_taken(room, SURVEY_PLACE, PLATFORM_TIER_PERSISTENT);
    ok = ok && (spare != EMBED_NULL) && (families->members != EMBED_NULL) && census_lines(text, size, families);
    if (ok)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = families->members, .bytes = EMBED_SIZEOF(CensusMember),
                         .scratch = spare, .count = (embed_word)families->count, .order = census_member_order);
    }
    platform_cell_released(spare, SURVEY_PLACE);
    platform_file_unmapped(bytes, size);
    return ok;
}

// the family of a deposit by the last line that names it
static const char *census_family(const CensusFamilies *families, const char *id)
{
    unsigned int low = 0u;
    unsigned int high = families->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int past =
            EMBED_CALL(memor.cmp, MemoriaCfg, .src = families->members[middle].id, .other = id, .bytes = CENSUS_ID) > 0;
        high = past ? middle : high;
        low = past ? low : (middle + 1u);
    }
    const int found = (low != 0u) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = families->members[low - 1u].id,
                                                 .other = id, .bytes = CENSUS_ID) == 0);
    return found ? families->members[low - 1u].family : "unrecorded";
}

// one deposit more in its family. 0 where the table of the families is full
static int census_grouped(CensusGroup *groups, unsigned int *count, const char *family, int passed)
{
    unsigned int at = 0u;
    while ((at < *count) && !survey_same(groups[at].name, family))
    {
        at += 1u;
    }
    if (at == CENSUS_GROUPS)
    {
        return 0;
    }
    if (at == *count)
    {
        groups[at] = (CensusGroup){0};
        (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .src = family, .dst = groups[at].name, .cap = CENSUS_ID);
        *count += 1u;
    }
    groups[at].total += 1u;
    groups[at].passed += passed ? 1u : 0u;
    return 1;
}

static void census_share_put(VerbaLinea *line, unsigned int part, unsigned int whole, const char *after)
{
    mmgr_line_fixed(line, (100.0 * (double)part) / (double)whole, 1u, 0u, EMBED_FALSE);
    mmgr_line_put(line, after);
}

static void census_put(VerbaLinea *line, const unsigned int *counts, unsigned int total)
{
    const unsigned int passed = counts[CRYSTAL_GATE_PASSED];
    mmgr_line_put(line, "  ");
    mmgr_line_decimal(line, total, 1u);
    mmgr_line_put(line, " entries under the cache\n\n  verdict                          entries  share\n");
    for (unsigned int at = 0u; at < CENSUS_TESTS; at += 1u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, s_names[s_order[at]], 33u);
        survey_count_put(line, counts[s_order[at]], 9u);
        census_share_put(line, counts[s_order[at]], total, "%\n");
    }
    mmgr_line_put(line, "\n  ");
    mmgr_line_decimal(line, passed, 1u);
    mmgr_line_put(line, " of ");
    mmgr_line_decimal(line, total, 1u);
    mmgr_line_put(line, " entries reach the exact reading, which is ");
    census_share_put(line, passed, total,
                     " percent.\n  Every reading that calls exact_points is quoting a number over that denominator\n"
                     "  and not over ");
    mmgr_line_decimal(line, total, 1u);
    mmgr_line_put(line, ".\n\n");
}

static void census_groups_put(VerbaLinea *line, CensusGroup *groups, unsigned int count)
{
    static CensusGroup s_spare[CENSUS_GROUPS];
    if (count < 2u)
    {
        return;
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = groups, .bytes = EMBED_SIZEOF(CensusGroup), .scratch = s_spare,
                     .count = (embed_word)count, .order = census_group_order);
    mmgr_line_put(line, "  family           entries  admitted   share\n");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(line, "  ");
        mmgr_line_put_columns(line, groups[at].name, 17u);
        survey_count_put(line, groups[at].total, 9u);
        survey_count_put(line, groups[at].passed, 11u);
        census_share_put(line, groups[at].passed, groups[at].total, "%\n");
    }
    mmgr_line_ch(line, '\n');
}

// Each deposit through the tests. 0 where one does not read
static int census_counted(VerbaLinea *line, const char *folder, const SurveyFiles *files,
                          const CensusFamilies *families)
{
    static CensusGroup s_groups[CENSUS_GROUPS];
    unsigned int counts[CENSUS_TESTS] = {0u};
    unsigned int groups = 0u;
    int ok = 1;
    for (unsigned int at = 0u; ok && (at < files->count); at += 1u)
    {
        CrystalDeposit deposit;
        char path[SURVEY_PATH];
        char id[CENSUS_ID];
        const char *const name = files->names[at].name;
        const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = SURVEY_NAME);
        ok = census_field(name, length - 4u, id) && survey_path(folder, name, path) &&
             (crystal_deposit_read(path, SURVEY_PLACE, &deposit) == CRYSTAL_READ);
        if (ok)
        {
            const CrystalGate test = crystal_gate(&deposit);
            counts[test] += 1u;
            ok = census_grouped(s_groups, &groups, census_family(families, id), test == CRYSTAL_GATE_PASSED);
            crystal_deposit_released(&deposit);
        }
        else
        {
            mmgr_line_put(line, "  ERROR: ");
            mmgr_line_put(line, name);
            mmgr_line_put(line, " does not read.\n\n");
        }
    }
    if (ok)
    {
        census_put(line, counts, files->count);
        census_groups_put(line, s_groups, groups);
    }
    return ok;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    const char *const folder = survey_option(argc, argv, "--cache", CENSUS_FOLDER);
    const char *const list = survey_option(argc, argv, "--families", CENSUS_FAMILIES);
    SurveyFiles files;
    CensusFamilies families = {0};
    mmgr_line_put(line, "\n  cache    ");
    mmgr_line_put(line, folder);
    mmgr_line_put(line, "\n  families ");
    mmgr_line_put(line, list);
    mmgr_line_put(line, "\n\n");
    const SurveyAnswer answer = survey_listed(folder, ".cif", &files);
    int ok = (answer == SURVEY_LISTED) && (files.count != 0u);
    if (answer != SURVEY_LISTED)
    {
        mmgr_line_put(line, "  ERROR: no directory at that cache path. This is not a census of zero.\n\n");
    }
    else if (files.count == 0u)
    {
        mmgr_line_put(line, "  ERROR: no .cif under that cache. This is not a census of zero.\n\n");
    }
    else if (!census_families(list, &families))
    {
        mmgr_line_put(line, "  ERROR: the list of the families does not read.\n\n");
        ok = 0;
    }
    ok = ok && census_counted(line, folder, &files, &families);
    platform_cell_released(families.members, SURVEY_PLACE);
    survey_released(&files);
    return ok ? 0 : 1;
}
