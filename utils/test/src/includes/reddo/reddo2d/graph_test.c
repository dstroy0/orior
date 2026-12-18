// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// graph_test.c: the check of the curves of the Graph. A linear step goes straight to the next key, and a stepped step
// holds its value up to it. A bezier of its own goes through its handles for each value. The bezier of a time puts its
// handles across the time and the value of the step. A table with too little room holds what fits, and says so. A key
// names each of its curves
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/graph.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// The skeleton of the check. The rotate of walk goes straight to 10, then holds 10 up to the last key. The translate of
// walk has a bezier of its own for x and y. The rotate of jump takes the bezier of its time
static const char s_text[] = "skeleton g\n"
                             "fps 10\n"
                             "bone hero\n"
                             "animation walk\n"
                             "time 0\n"
                             "hero.rotate(deg 0)\n"
                             "hero.translate(px 0 0) curve bezier 0.1 0 0.2 4 0.1 0 0.3 8\n"
                             "time 0.5 curve stepped\n"
                             "hero.rotate(deg 10)\n"
                             "hero.translate(px 10 20)\n"
                             "time 1\n"
                             "hero.rotate(deg 20)\n"
                             "end\n"
                             "animation jump\n"
                             "time 0 curve bezier 0.25 0 0.75 1\n"
                             "hero.rotate(deg 0)\n"
                             "time 2\n"
                             "hero.rotate(deg 40)\n"
                             "end\n";

// the text of the check read into the skeleton of the check: 1 where it reads whole
static int skeleton_read(void)
{
    const unsigned int length = (unsigned int)(sizeof(s_text) - 1u);
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > sizeof(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_cli_view_owner, .line_out = &line) == REDDO2D_READ;
}

// whether `one` is within a thousandth of `other`
static int near(double one, double other)
{
    const double apart = one - other;
    return (apart < 0.001) && (apart > -0.001);
}

// whether the value `one` is within a thousandth of `other`
static int near_value(float one, float other)
{
    const float apart = one - other;
    return (apart < 0.001f) && (apart > -0.001f);
}

// The rows and the keys of the Dopesheet of the animation `animation`, with the bone hero expanded
typedef struct
{
    Reddo2dDopesheetRow rows[8];
    Reddo2dDopesheetKey keys[32];
    unsigned int rows_count;
    unsigned int keys_count;
} GraphSheet;

static int sheet_made(GraphSheet *sheet, unsigned int animation)
{
    const unsigned int hero =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = "hero");
    return EMBED_CALL(reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = animation,
                      .expanded = &hero, .expansions = 1u, .rows_out = sheet->rows, .rows_room = 8u,
                      .keys_out = sheet->keys, .keys_room = 32u, .rows_count_out = &sheet->rows_count,
                      .keys_count_out = &sheet->keys_count, .owner = g_cli_view_owner) == REDDO2D_READ;
}

// The curve `value` of the row `row` of `sheet` traced at the room of `room` points. The answer is that of the trace
static unsigned int traced(const GraphSheet *sheet, unsigned int row, unsigned int value, Reddo2dGraphKey *keys,
                           Reddo2dGraphPoint *points, unsigned int room, unsigned int *count)
{
    return EMBED_CALL(reddo2d_graph.traced, Reddo2dGraphCfg, .skeleton_read = &s_skeleton,
                      .keys_read = &sheet->keys[sheet->rows[row].first], .count = sheet->rows[row].keys, .value = value,
                      .keys_out = keys, .points_out = points, .points_room = room, .points_count_out = count);
}

static void graph_checked(void)
{
    GraphSheet sheet;
    Reddo2dGraphKey keys[8];
    Reddo2dGraphPoint points[64];
    unsigned int count = 0u;
    cli_check(skeleton_read() && sheet_made(&sheet, 0u) && (sheet.rows_count == 4u) &&
                  (sheet.rows[2].timeline == REDDO2D_TIMELINE_ROTATE) &&
                  (sheet.rows[3].timeline == REDDO2D_TIMELINE_TRANSLATE),
              "the Dopesheet of walk has a row of each timeline of hero");
    cli_check((traced(&sheet, 2u, 0u, keys, points, 64u, &count) == REDDO2D_READ) && (count == 4u) &&
                  near(points[1].time, 0.5) && near_value(points[1].value, 10.0f) && near(points[2].time, 1.0) &&
                  near_value(points[2].value, 10.0f) && near_value(points[3].value, 20.0f) && (keys[0].handled == 0u) &&
                  (keys[1].line == 9u),
              "a linear step goes straight to the next key, and a stepped step holds its value up to it");
    const unsigned int bezier = 2u + REDDO2D_GRAPH_STEPS - 1u;
    cli_check((traced(&sheet, 3u, 0u, keys, points, 64u, &count) == REDDO2D_READ) && (count == bezier) &&
                  (keys[0].handled == 1u) && near_value(keys[0].handles[1], 0.0f) &&
                  near_value(keys[0].handles[2], 0.2f) && near_value(keys[0].handles[3], 4.0f) &&
                  (keys[1].handled == 0u) && near_value(points[count - 1u].value, 10.0f),
              "a bezier of its own goes through the handles of x");
    cli_check((traced(&sheet, 3u, 1u, keys, points, 64u, &count) == REDDO2D_READ) && (count == bezier) &&
                  near_value(keys[0].handles[2], 0.3f) && near_value(keys[0].handles[3], 8.0f) &&
                  near_value(points[count - 1u].value, 20.0f) && (points[REDDO2D_GRAPH_STEPS / 2u].value < 10.0f),
              "a bezier of its own goes through the handles of y, apart from x");
    cli_check((traced(&sheet, 2u, 0u, keys, points, 3u, &count) == REDDO2D_TABLE_FULL) && (count == 3u),
              "a table with too little room holds the points that fit, and says so");
    cli_check(sheet_made(&sheet, 1u) && (traced(&sheet, 2u, 0u, keys, points, 64u, &count) == REDDO2D_READ) &&
                  (keys[0].handled == 1u) && near_value(keys[0].handles[0], 0.5f) &&
                  near_value(keys[0].handles[1], 0.0f) && near_value(keys[0].handles[2], 1.5f) &&
                  near_value(keys[0].handles[3], 40.0f),
              "the bezier of a time puts its handles across the time and the value of the step");
    (void)sheet_made(&sheet, 0u);
    const Reddo2dKey *const translate = &s_skeleton.keys[sheet.keys[sheet.rows[3].first].key];
    const Reddo2dKey *const rotate = &s_skeleton.keys[sheet.keys[sheet.rows[2].first].key];
    const char *const y = EMBED_CALL(reddo2d_graph.name, Reddo2dGraphCfg, .skeleton_read = &s_skeleton,
                                     .key_read = translate, .value = 1u);
    const char *const one =
        EMBED_CALL(reddo2d_graph.name, Reddo2dGraphCfg, .skeleton_read = &s_skeleton, .key_read = rotate, .value = 0u);
    cli_check(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = y, .other = "y", .cap = 8u) && (one[0] == '\0'),
              "a key names each of its curves, and a key of one curve gives the empty name");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    graph_checked();
    return cli_on_check();
}
