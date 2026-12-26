// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_foot_row_test.c: the check of the rows of the Dopesheet and of the Graph, with no editor
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_foot_row.h"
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

#define BONE(at_) REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, at_)
#define EVENT(at_) REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_EVENT, at_)

// the overview, the bone 70 with one timeline, the bone 2, and an event
static const R2dSkeletonSheetRow s_sheet[5] = {
    {.kind = REDDO2D_DOPESHEET_OVERVIEW, .target = REDDO2D_NONE, .first = 0u, .keys = 2u},
    {.kind = REDDO2D_DOPESHEET_RECORD, .target = BONE(70u), .line = 9u, .first = 2u, .keys = 1u},
    {.kind = REDDO2D_DOPESHEET_TIMELINE, .target = BONE(70u), .line = 9u, .first = 3u, .keys = 1u},
    {.kind = REDDO2D_DOPESHEET_RECORD, .target = BONE(2u), .line = 4u, .first = 4u, .keys = 1u},
    {.kind = REDDO2D_DOPESHEET_RECORD, .target = EVENT(0u), .line = 3u, .first = 5u, .keys = 1u}};
static const R2dSkeletonSheetKey s_sheet_keys[6] = {{.line = 20u}, {.line = 21u}, {.line = 20u},
                                                    {.line = 20u}, {.line = 21u}, {.line = 22u}};

// a bone with a property of two curves, the second with no name and its dot off. Then a property with no curve
static const R2dSkeletonGraphRow s_graph[4] = {
    {.kind = REDDO2D_DOPESHEET_RECORD, .target = BONE(1u), .line = 5u},
    {.kind = REDDO2D_DOPESHEET_TIMELINE, .shown = 1u, .curves = 2u, .first_key = 0u, .keys = 2u},
    {.kind = REDDO2D_DOPESHEET_TIMELINE, .curves = 2u, .part = 1u, .first_key = 2u, .keys = 2u},
    {.kind = REDDO2D_DOPESHEET_TIMELINE, .shown = 1u, .line = 33u, .keys = 3u}};
static const R2dSkeletonGraphKey s_graph_keys[4] = {{.line = 30u}, {.line = 31u}, {.line = 30u}, {.line = 31u}};

static void sheet_checked(void)
{
    R2dSkeletonFootRowCfg read = {.sheet_read = s_sheet, .count = 5u, .first = 2u, .sheet_keys = s_sheet_keys};
    const R2dSkeletonFootBones bones = r2d_skeleton_foot_row.bones(&read);
    cli_check((bones.count == 2u) && (bones.nodes[0] == BONE(70u)) && (bones.nodes[1] == BONE(2u)) &&
                  (bones.starts[0] == 1u) && (bones.starts[1] == 3u) && (bones.starts[2] == 4u) && (bones.first == 2u),
              "each bone has its first row, and an event stands after the last bone");
    unsigned long long bits[REDDO2D_BONES / 64u] = {~0ULL};
    read.bits_out = bits;
    cli_check((r2d_skeleton_foot_row.picked(&read) == 9u) && (bits[0] == 4ULL) && (bits[1] == 64ULL),
              "each bone with a row has a bit, and the first bone gives the line");
    read.sheet_read = &s_sheet[4];
    read.count = 1u;
    cli_check((r2d_skeleton_foot_row.picked(&read) == 3u) && (bits[0] == 0ULL) && (bits[1] == 0ULL),
              "rows with no bone give the line of their first record");
    unsigned int lines[8] = {0u};
    read.sheet_read = s_sheet;
    read.count = 5u;
    read.lines_out = lines;
    read.room = 8u;
    cli_check((r2d_skeleton_foot_row.lines(&read) == 4u) && (lines[0] == 20u) && (lines[2] == 21u) && (lines[3] == 22u),
              "each row but the overview gives the lines of its keys");
    read.room = 3u;
    cli_check(r2d_skeleton_foot_row.lines(&read) == 3u, "a full table takes no more lines");
}

static void graph_checked(void)
{
    unsigned int lines[8] = {0u};
    const R2dSkeletonFootRowCfg read = {
        .graph_read = s_graph, .count = 4u, .first = 3u, .graph_keys = s_graph_keys, .lines_out = lines, .room = 8u};
    const R2dSkeletonFootBones bones = r2d_skeleton_foot_row.bones(&read);
    cli_check((bones.count == 1u) && (bones.starts[0] == 0u) && (bones.starts[1] == 3u) && (bones.first == 2u),
              "a curve with no name has no row");
    cli_check((r2d_skeleton_foot_row.lines(&read) == 3u) && (lines[0] == 30u) && (lines[1] == 31u) && (lines[2] == 33u),
              "a curve with its dot on gives its lines, and a property with no curve gives its own line");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    sheet_checked();
    graph_checked();
    return cli_on_check();
}
