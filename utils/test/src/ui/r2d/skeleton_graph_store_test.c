// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_graph_store_test.c: the check of the curves that Store of the Graph keeps
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_graph_store.h"
#include "../cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

static R2dSkeletonGraphCurves s_curves;

// a row of the curve `value` of the timeline `timeline` of the record `record`, with `points` points from `first`
static R2dSkeletonGraphRow row_made(const char *record, unsigned int timeline, unsigned int value, unsigned int first,
                                    unsigned int points)
{
    R2dSkeletonGraphRow row = {.kind = REDDO2D_DOPESHEET_TIMELINE,
                               .timeline = timeline,
                               .value = value,
                               .first_point = first,
                               .points = points};
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row.record, .src = record, .cap = REDDO2D_CHAIN_BYTES);
    return row;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    s_curves.rows[0] = row_made("root.leg", REDDO2D_TIMELINE_ROTATE, 0u, 2u, 2u);
    s_curves.rows[1] = (R2dSkeletonGraphRow){.kind = REDDO2D_DOPESHEET_RECORD};
    s_curves.rows[2] = row_made("root.arm", REDDO2D_TIMELINE_TRANSLATE, 1u, 0u, 2u);
    s_curves.rows[3] = row_made("root.arm", REDDO2D_TIMELINE_ROTATE, 0u, 4u, 1u);
    s_curves.points[2] = (R2dSkeletonGraphPoint){.frame = 0.0f, .value = 10.0f};
    s_curves.points[3] = (R2dSkeletonGraphPoint){.frame = 10.0f, .value = 20.0f};
    EMBED_CALL(r2d_skeleton_graph_store.sorted, R2dSkeletonGraphStoreCfg, .curves = &s_curves, .rows_count = 4u,
               .owner = g_view_owner);
    cli_check((s_curves.count == 3u) && (s_curves.rows[0].first_point == 4u) && (s_curves.rows[1].first_point == 0u) &&
                  (s_curves.rows[2].first_point == 2u),
              "the store has its curves by record, timeline and curve, and no other row");

    R2dSkeletonGraphRow rows[3] = {row_made("root.leg", REDDO2D_TIMELINE_ROTATE, 0u, 0u, 0u),
                                   row_made("root.leg", REDDO2D_TIMELINE_ROTATE, 1u, 0u, 0u),
                                   row_made("root.arm", REDDO2D_TIMELINE_TRANSLATE, 1u, 0u, 0u)};
    EMBED_CALL(r2d_skeleton_graph_store.matched, R2dSkeletonGraphStoreCfg, .rows = rows, .rows_count = 3u,
               .curves_read = &s_curves);
    cli_check((rows[0].stored_first == 2u) && (rows[0].stored_points == 2u) && (rows[1].stored_points == 0u) &&
                  (rows[2].stored_points == 2u),
              "a curve finds the same curve of the store, and another curve finds none");
    cli_check(EMBED_CALL(r2d_skeleton_graph_store.value, R2dSkeletonGraphStoreCfg, .curves_read = &s_curves,
                         .row = &rows[0], .frame = 5.0f, .value = 1.0f) == 15.0f,
              "the store gives the value between two points");
    cli_check((EMBED_CALL(r2d_skeleton_graph_store.value, R2dSkeletonGraphStoreCfg, .curves_read = &s_curves,
                          .row = &rows[0], .frame = 90.0f, .value = 1.0f) == 20.0f) &&
                  (EMBED_CALL(r2d_skeleton_graph_store.value, R2dSkeletonGraphStoreCfg, .curves_read = &s_curves,
                              .row = &rows[0], .frame = -9.0f, .value = 1.0f) == 10.0f),
              "a frame past an end takes the value of the end");
    cli_check((EMBED_CALL(r2d_skeleton_graph_store.value, R2dSkeletonGraphStoreCfg, .curves_read = &s_curves,
                          .row = &rows[1], .frame = 5.0f, .value = 1.0f) == 1.0f) &&
                  (EMBED_CALL(r2d_skeleton_graph_store.value, R2dSkeletonGraphStoreCfg, .row = &rows[0], .frame = 5.0f,
                              .value = 1.0f) == 1.0f),
              "a curve that the store does not have keeps its value");
    EMBED_CALL(r2d_skeleton_graph_store.matched, R2dSkeletonGraphStoreCfg, .rows = rows, .rows_count = 3u);
    cli_check((rows[0].stored_points == 0u) && (rows[2].stored_points == 0u), "with no store, no curve has a kept one");
    return cli_on_check();
}
