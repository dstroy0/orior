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

// a skeleton whose animation keys an attachment, the draw order, an event and a color
static const char s_items[] = "skeleton items\n"
                              "fps 10\n"
                              "bone root\n"
                              "slot root.near attachment block\n"
                              "slot root.far\n"
                              "event step\n"
                              "skin default\n"
                              "attachment root.near.block region\n"
                              "rect 0 0 12 12 color c03030ff\n"
                              "end\n"
                              "end\n"
                              "animation swing\n"
                              "time 0\n"
                              "root.near.attachment(block)\n"
                              "root.near.rgba(ffffffff)\n"
                              "root.near.draworder(1)\n"
                              "time 1\n"
                              "event step\n"
                              "root.near.rgba(ff8080ff)\n"
                              "end\n";

// 1 where the `length` bytes at `text` read into the skeleton
static int skeleton_read(const char *text, unsigned int length)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// the curves of each record of the skeleton that `filter` shows
static R2dSkeletonCurvesCount curves_traced(R2dSkeletonFilter filter)
{
    return EMBED_CALL(r2d_skeleton_curves.traced, R2dSkeletonCurvesCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                      .filter = filter, .sheet_rows = CHECK_SHEET_ROWS, .sheet_keys = CHECK_SHEET_KEYS,
                      .rows_out = s_rows, .keys_out = s_keys, .points_out = s_points, .owner = g_view_owner);
}

// 1 where the row `at` has the name `name` and the place `part` among the curves of its property
static int row_named(unsigned int at, const char *name, unsigned int part)
{
    return (s_rows[at].part == part) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_rows[at].name, .other = name, .cap = REDDO2D_CHAIN_BYTES);
}

// A property with no curve has a row. The events and the draw order with keys come after the bones
static void items_checked(void)
{
    cli_check(skeleton_read(s_items, (unsigned int)(EMBED_SIZEOF(s_items) - 1u)), "the skeleton of the items reads");
    const R2dSkeletonCurvesCount all = curves_traced((R2dSkeletonFilter){.on = 0});
    unsigned int attached = 0u;
    unsigned int colors = 0u;
    unsigned int records = 0u;
    for (unsigned int at = 0u; at < all.rows; at += 1u)
    {
        attached = (s_rows[at].timeline == REDDO2D_TIMELINE_ATTACHMENT) ? at : attached;
        // a curve of the color adds 1, and each other row adds 0
        colors += (s_rows[at].timeline == REDDO2D_TIMELINE_RGBA) ? 1u : 0u;
        records += (s_rows[at].kind == REDDO2D_DOPESHEET_RECORD) ? 1u : 0u;
    }
    cli_check((attached != 0u) && row_named(attached, "Attach: near", 0u) && (s_rows[attached].keys == 0u) &&
                  (s_rows[attached].points == 0u) && (s_rows[attached].curves == 0u),
              "Attach has a row with no key and no point");
    cli_check((colors == 4u) && (all.keys == 8u), "the color has a curve for each of its four values");
    const unsigned int one = s_rows[all.rows - 2u].timeline;
    const unsigned int other = s_rows[all.rows - 1u].timeline;
    cli_check((records == 3u) && (all.records == 1u) &&
                  (((one == REDDO2D_TIMELINE_EVENT) && (other == REDDO2D_TIMELINE_DRAWORDER)) ||
                   ((one == REDDO2D_TIMELINE_DRAWORDER) && (other == REDDO2D_TIMELINE_EVENT))),
              "the event and the draw order come last, and the count of the bones leaves them out");
    const R2dSkeletonCurvesCount events =
        curves_traced((R2dSkeletonFilter){.on = 1, .mask = 1u << R2D_SKELETON_FILTER_EVENT});
    cli_check((events.rows != 0u) && (s_rows[events.rows - 1u].timeline == REDDO2D_TIMELINE_EVENT) &&
                  (events.rows < all.rows) && (events.keys == 0u),
              "the filter of the events shows the event and leaves out the draw order");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    cli_check(skeleton_read(s_text, (unsigned int)(EMBED_SIZEOF(s_text) - 1u)), "the skeleton of the check reads");
    const R2dSkeletonCurvesCount all = curves_traced((R2dSkeletonFilter){.on = 0});
    // the overview, two records, the curve of Rotate, and the curves of X and of Y
    cli_check((all.rows == 6u) && (all.records == 2u) && (all.keys == 6u) && (all.points != 0u),
              "each record shows its curves, and Translate has one of X and one of Y");
    cli_check(row_named(2u, "Rotate", 0u) && row_named(4u, "Translate", 0u) && row_named(5u, "Translate", 1u),
              "the first curve of Translate shows the name of the property, and the second one follows it");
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
    const R2dSkeletonCurvesCount up =
        curves_traced((R2dSkeletonFilter){.on = 1, .mask = 1u << R2D_SKELETON_FILTER_TRANSLATE_Y});
    cli_check((up.keys == 2u) && row_named(up.rows - 1u, "Translate Y", 0u),
              "a curve that the filter leaves alone shows its own word");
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
    items_checked();
    return cli_on_check();
}
