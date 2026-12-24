// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_curves_test.c: the check of the curves of the Graph and of their filters, made from a skeleton with no
// editor. The animation keys the rotation of one bone and the place of another
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_curves.h"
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

// the cell of the tables of the skeleton, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 14u)
#define CHECK_SHEET_ROWS 64u
#define CHECK_SHEET_KEYS 64u

static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static R2dSkeletonGraphRow s_rows[R2D_SKELETON_GRAPH_ROWS];
static R2dSkeletonGraphKey s_keys[R2D_SKELETON_GRAPH_KEYS];
static R2dSkeletonGraphPoint s_points[R2D_SKELETON_GRAPH_POINTS];
static const char s_text[] = "skeleton swing\n"
                             "fps 10\n"
                             "bone root\n"
                             "bone root.arm x 4\n"
                             "animation swing\n"
                             "time 0\n"
                             "root.rotate(deg 0)\n"
                             "root.arm.translate(px 0 0)\n"
                             "time 1\n"
                             "root.rotate(deg 90)\n"
                             "root.arm.translate(px 3 5)\n"
                             "end\n";

// 1 where the text of the check reads into the skeleton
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
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// the curves of each record of the skeleton that `filter` shows
static R2dSkeletonCurvesCount curves_traced(R2dSkeletonFilter filter)
{
    return EMBED_CALL(r2d_skeleton_curves.traced, R2dSkeletonCurvesCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                      .filter = filter, .sheet_rows = CHECK_SHEET_ROWS, .sheet_keys = CHECK_SHEET_KEYS,
                      .rows_out = s_rows, .keys_out = s_keys, .points_out = s_points, .owner = g_view_owner);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    cli_check(skeleton_read(), "the skeleton of the check reads");
    const R2dSkeletonCurvesCount all = curves_traced((R2dSkeletonFilter){.on = 0});
    // the overview, two records, the curve of Rotate, and the curves of X and of Y
    cli_check((all.rows == 6u) && (all.records == 2u) && (all.keys == 6u) && (all.points != 0u),
              "each record shows its curves, and Translate has one of X and one of Y");
    cli_check((s_rows[0].kind == REDDO2D_DOPESHEET_OVERVIEW) && (s_rows[1].kind == REDDO2D_DOPESHEET_RECORD) &&
                  (s_rows[2].timeline == REDDO2D_TIMELINE_ROTATE),
              "the overview comes first, then a record, and then its curves");
    cli_check((s_keys[0].frame == 0.0f) && (s_keys[1].frame == 10.0f) && (s_keys[1].value == 90.0f),
              "a key stands at its frame and its value");
    const unsigned int bone = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u);
    const R2dSkeletonCurvesCount one =
        EMBED_CALL(r2d_skeleton_curves.made, R2dSkeletonCurvesCfg, .skeleton_read = &s_skeleton, .places = &bone,
                   .places_count = 1u, .sheet_rows = CHECK_SHEET_ROWS, .sheet_keys = CHECK_SHEET_KEYS,
                   .rows_out = s_rows, .keys_out = s_keys, .points_out = s_points, .owner = g_view_owner);
    cli_check((one.records == 1u) && (one.rows == 4u) && (one.keys == 4u),
              "one record gives the overview, its row and its curves alone");
    const R2dSkeletonCurvesCount turns =
        curves_traced((R2dSkeletonFilter){.on = 1, .mask = 1u << R2D_SKELETON_FILTER_ROTATE});
    cli_check((turns.keys == 2u) && (s_rows[2].timeline == REDDO2D_TIMELINE_ROTATE),
              "the filter Rotate shows the curve of Rotate alone");
    const R2dSkeletonCurvesCount tool = curves_traced(
        (R2dSkeletonFilter){.on = 1, .mask = 1u << R2D_SKELETON_FILTER_TOOL, .tool = REDDO2D_TOOL_TRANSLATE});
    cli_check(tool.keys == 4u, "Current tool with Translate shows the curves of X and of Y");
    const R2dSkeletonCurvesCount posing = curves_traced(
        (R2dSkeletonFilter){.on = 1, .mask = 1u << R2D_SKELETON_FILTER_TOOL, .tool = REDDO2D_TOOL_SHEAR + 1u});
    cli_check(posing.keys == 6u, "Current tool with the Pose tool shows Rotate and Translate");
    const unsigned int both =
        EMBED_CALL(r2d_skeleton_filter_row.bits, R2dSkeletonFilterRowCfg, .at = R2D_SKELETON_FILTER_TRANSLATE);
    cli_check((both == ((1u << R2D_SKELETON_FILTER_TRANSLATE_X) | (1u << R2D_SKELETON_FILTER_TRANSLATE_Y))) &&
                  (EMBED_CALL(r2d_skeleton_filter_row.bits, R2dSkeletonFilterRowCfg, .at = R2D_SKELETON_FILTERS) == 0u),
              "Translate has the bits of its X and of its Y, and a place past the menu has none");
    return cli_on_check();
}
