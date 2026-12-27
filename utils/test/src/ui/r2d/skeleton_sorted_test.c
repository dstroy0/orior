// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_sorted_test.c: the check of the sort and the binary search of the tables, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_sorted.h"
#include "../cli/cli_check.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// a record with a name of 64 bits, and the place that it had before a sort
typedef struct
{
    unsigned long long name;
    unsigned int place;
} NamedRecord;

static void lines_checked(void)
{
    unsigned int lines[6] = {9u, 4u, 9u, 1u, 4u, 7u};
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = lines, .count = 6u, .owner = g_view_owner);
    cli_check((count == 4u) && (lines[0] == 1u) && (lines[1] == 4u) && (lines[2] == 7u) && (lines[3] == 9u),
              "the lines are in their order, each one once");
    cli_check(EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = lines, .count = count,
                         .bytes = EMBED_SIZEOF(lines[0]), .name = 7ULL) &&
                  !EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = lines, .count = count,
                              .bytes = EMBED_SIZEOF(lines[0]), .name = 8ULL) &&
                  !EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = lines, .count = count,
                              .bytes = EMBED_SIZEOF(lines[0]), .name = 99ULL),
              "a table has its own lines alone");
    cli_check((EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = lines, .count = 1u,
                          .owner = g_view_owner) == 1u) &&
                  (EMBED_CALL(r2d_skeleton_sorted.lines, R2dSkeletonSortedCfg, .dst = lines, .count = 0u,
                              .owner = g_view_owner) == 0u),
              "a table of one line or none stays");
}

static void records_checked(void)
{
    NamedRecord records[4] = {{7ULL << 40u, 0u}, {3ULL << 40u, 1u}, {7ULL << 40u, 2u}, {5u, 3u}};
    const unsigned int count =
        EMBED_CALL(r2d_skeleton_sorted.made, R2dSkeletonSortedCfg, .dst = records, .count = 4u,
                   .bytes = EMBED_SIZEOF(NamedRecord), .order = r2d_skeleton_sorted.name_order, .owner = g_view_owner);
    cli_check((count == 4u) && (records[0].place == 3u) && (records[1].place == 1u) && (records[2].place == 0u) &&
                  (records[3].place == 2u),
              "two records of one name keep their order");
    cli_check(EMBED_CALL(r2d_skeleton_sorted.place, R2dSkeletonSortedCfg, .src = records, .count = count,
                         .bytes = EMBED_SIZEOF(NamedRecord), .name = 7ULL << 40u, .wide = 1) == 2u,
              "the place is the first record of the name");
    cli_check(EMBED_CALL(r2d_skeleton_sorted.place, R2dSkeletonSortedCfg, .src = records, .count = count,
                         .bytes = EMBED_SIZEOF(NamedRecord), .name = 8ULL << 40u, .wide = 1) == count,
              "a name past the table has the count as its place");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    lines_checked();
    records_checked();
    return cli_on_check();
}
