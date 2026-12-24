// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_curves.c: the rows, the keys and the points of the curves of the Graph, made from an animation of the
// skeleton
#include "skeleton_curves.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/platform/platform_pool.h"
#include "../../../includes/text/text.h"

#include "cellularum_laboro/cellularum_laboro.h"

// The curves of the row of a timeline `sheet`, with the keys of the Dopesheet and the name of the record. The curves go
// first into `keys` and `points`, cells of the room of the Graph. The counts of the tables go into `count`
typedef struct
{
    const R2dSkeletonCurvesCfg *args;
    const Reddo2dDopesheetRow *sheet;
    const Reddo2dDopesheetKey *sheet_keys;
    const char *record;
    Reddo2dGraphKey *keys;
    Reddo2dGraphPoint *points;
    R2dSkeletonCurvesCount *count;
} GraphCurve;

// The curve `value` of the row of `curve` put as a row of the Graph, with its keys and its points at the frames of the
// skeleton. A full table keeps the rows, the keys and the points that fit
static void graph_curve_put(const GraphCurve *curve, unsigned int value, unsigned int curves)
{
    const R2dSkeletonCurvesCfg *const args = curve->args;
    R2dSkeletonCurvesCount *const count = curve->count;
    const Reddo2dDopesheetRow *const sheet = curve->sheet;
    const unsigned int room = R2D_SKELETON_GRAPH_KEYS - count->keys;
    if ((count->rows >= R2D_SKELETON_GRAPH_ROWS) || (sheet->keys > room))
    {
        return;
    }
    const Reddo2dKey *const first = &args->skeleton_read->keys[curve->sheet_keys[sheet->first].key];
    unsigned int points = 0u;
    (void)EMBED_CALL(reddo2d_graph.traced, Reddo2dGraphCfg, .skeleton_read = args->skeleton_read,
                     .keys_read = &curve->sheet_keys[sheet->first], .count = sheet->keys, .value = value,
                     .keys_out = curve->keys, .points_out = curve->points,
                     .points_room = R2D_SKELETON_GRAPH_POINTS - count->points, .points_count_out = &points);
    R2dSkeletonGraphRow *const row = &args->rows_out[count->rows];
    *row = (R2dSkeletonGraphRow){REDDO2D_DOPESHEET_TIMELINE,
                                 0u,
                                 first->line,
                                 sheet->timeline,
                                 value,
                                 curves,
                                 count->points,
                                 points,
                                 count->keys,
                                 sheet->keys,
                                 "",
                                 ""};
    VerbaLinea name = mmgr_line_over(row->name, sizeof(row->name));
    (void)mmgr_line_put(&name, EMBED_CALL(reddo2d_skeleton.timeline, Reddo2dSkeletonCfg, .timeline = sheet->timeline));
    const char *const part = EMBED_CALL(reddo2d_graph.name, Reddo2dGraphCfg, .skeleton_read = args->skeleton_read,
                                        .key_read = first, .value = value);
    if (part[0] != '\0')
    {
        (void)mmgr_line_put(&name, " ");
        (void)mmgr_line_put(&name, part);
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->record, .src = curve->record, .cap = REDDO2D_CHAIN_BYTES);
    for (unsigned int setup = 0u; setup < 2u; setup += 1u)
    {
        float rest[REDDO2D_CURVES] = {0.0f};
        EMBED_CALL(reddo2d_skeleton.rested, Reddo2dSkeletonCfg, .skeleton_read = args->skeleton_read, .key_read = first,
                   .values_out = rest, .setup = (int)setup);
        row->rest[setup] = rest[value];
    }
    // a time of an animation is a few minutes, and its frame is far inside a float
    const float fps = (float)args->skeleton_read->fps;
    for (unsigned int at = 0u; at < points; at += 1u)
    {
        args->points_out[count->points + at] =
            (R2dSkeletonGraphPoint){(float)curve->points[at].time * fps, curve->points[at].value};
    }
    for (unsigned int at = 0u; at < sheet->keys; at += 1u)
    {
        const Reddo2dGraphKey *const key = &curve->keys[at];
        args->keys_out[count->keys + at] =
            (R2dSkeletonGraphKey){(float)key->time * fps,
                                  key->value,
                                  key->line,
                                  0u,
                                  key->handled,
                                  {key->handles[0] * fps, key->handles[1], key->handles[2] * fps, key->handles[3]},
                                  key->curve,
                                  key->automatic,
                                  key->separate};
    }
    count->points += points;
    count->keys += sheet->keys;
    count->rows += 1u;
}

// A row of the overview or of a record put as a row of the Graph, where the room holds it
static void graph_row_put(const R2dSkeletonCurvesCfg *args, const Reddo2dDopesheetRow *sheet,
                          R2dSkeletonCurvesCount *count)
{
    if (count->rows >= R2D_SKELETON_GRAPH_ROWS)
    {
        return;
    }
    R2dSkeletonGraphRow *const row = &args->rows_out[count->rows];
    *row = (R2dSkeletonGraphRow){sheet->kind, 0u, sheet->line, REDDO2D_NONE, 0u, 0u, 0u, 0u, 0u, 0u, "", ""};
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->name,
               .src = EMBED_CALL(reddo2d_dopesheet.name, Reddo2dDopesheetCfg, .skeleton_read = args->skeleton_read,
                                 .animation = args->animation, .row = sheet),
               .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->record,
               .src = EMBED_CALL(reddo2d_dopesheet.record, Reddo2dDopesheetCfg, .skeleton_read = args->skeleton_read,
                                 .row = sheet),
               .cap = REDDO2D_CHAIN_BYTES);
    count->rows += 1u;
}

// Each row of the Dopesheet of an expanded record put into the Graph: the overview, each expanded record, and each
// curve of its timelines
static void graph_rows_put(const GraphCurve *curve, const Reddo2dDopesheetRow *rows, unsigned int count)
{
    const Reddo2dSkeleton *const skeleton = curve->args->skeleton_read;
    int expanded = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dDopesheetRow *const sheet = &rows[at];
        expanded = (sheet->kind == REDDO2D_DOPESHEET_RECORD) ? (sheet->expanded != 0u) : expanded;
        if ((sheet->kind == REDDO2D_DOPESHEET_OVERVIEW) || ((sheet->kind == REDDO2D_DOPESHEET_RECORD) && expanded))
        {
            graph_row_put(curve->args, sheet, curve->count);
            // a row of a record adds 1, and the overview adds 0
            curve->count->records += (unsigned int)(sheet->kind == REDDO2D_DOPESHEET_RECORD);
            continue;
        }
        if ((sheet->kind != REDDO2D_DOPESHEET_TIMELINE) || !expanded)
        {
            continue;
        }
        const unsigned int curves = EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                               .key_read = &skeleton->keys[curve->sheet_keys[sheet->first].key]);
        GraphCurve put = *curve;
        put.sheet = sheet;
        put.record = EMBED_CALL(reddo2d_dopesheet.record, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .row = sheet);
        for (unsigned int value = 0u; value < curves; value += 1u)
        {
            if (EMBED_CALL(r2d_skeleton_filter_row.passed, R2dSkeletonFilterRowCfg, .skeleton_read = skeleton,
                           .sheet = sheet, .value = value, .filter = curve->args->filter))
            {
                graph_curve_put(&put, value, curves);
            }
        }
    }
}

R2dSkeletonCurvesCount r2d_skeleton_curves_made(const R2dSkeletonCurvesCfg *args)
{
    Reddo2dDopesheetRow *const rows =
        g_platform_guard->temporary_buf_alloc((size_t)args->sheet_rows * sizeof(Reddo2dDopesheetRow), args->owner);
    Reddo2dDopesheetKey *const sheet_keys =
        g_platform_guard->temporary_buf_alloc((size_t)args->sheet_keys * sizeof(Reddo2dDopesheetKey), args->owner);
    Reddo2dGraphKey *const keys =
        g_platform_guard->temporary_buf_alloc((size_t)R2D_SKELETON_GRAPH_KEYS * sizeof(Reddo2dGraphKey), args->owner);
    Reddo2dGraphPoint *const points = g_platform_guard->temporary_buf_alloc(
        (size_t)R2D_SKELETON_GRAPH_POINTS * sizeof(Reddo2dGraphPoint), args->owner);
    R2dSkeletonCurvesCount count = {0u, 0u, 0u, 0u};
    if ((rows != NULL) && (sheet_keys != NULL) && (keys != NULL) && (points != NULL))
    {
        unsigned int rows_count = 0u;
        unsigned int keys_count = 0u;
        (void)EMBED_CALL(reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = args->skeleton_read,
                         .animation = args->animation, .expanded = args->places, .expansions = args->places_count,
                         .rows_out = rows, .rows_room = args->sheet_rows, .keys_out = sheet_keys,
                         .keys_room = args->sheet_keys, .rows_count_out = &rows_count, .keys_count_out = &keys_count,
                         .owner = args->owner, .key_kept = args->key_kept);
        const GraphCurve curve = {args, NULL, sheet_keys, "", keys, points, &count};
        graph_rows_put(&curve, rows, rows_count);
    }
    void *const cells[4] = {points, keys, sheet_keys, rows};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cells[at] != NULL)
        {
            g_platform_guard->buf_release(cells[at], args->owner);
        }
    }
    return count;
}

R2dSkeletonCurvesCount r2d_skeleton_curves_traced(const R2dSkeletonCurvesCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    // the places of the bones, the slots and the constraints, in the order of their kind and index, and so sorted
    unsigned int every[REDDO2D_BONES + REDDO2D_SLOTS + REDDO2D_CONSTRAINTS];
    const unsigned int kinds[3] = {REDDO2D_SKELETON_BONE, REDDO2D_SKELETON_SLOT, REDDO2D_SKELETON_CONSTRAINT};
    const unsigned int counts[3] = {(skeleton->count.bones < REDDO2D_BONES) ? skeleton->count.bones : REDDO2D_BONES,
                                    (skeleton->count.slots < REDDO2D_SLOTS) ? skeleton->count.slots : REDDO2D_SLOTS,
                                    (skeleton->count.constraints < REDDO2D_CONSTRAINTS) ? skeleton->count.constraints
                                                                                        : REDDO2D_CONSTRAINTS};
    unsigned int places = 0u;
    for (unsigned int kind = 0u; kind < 3u; kind += 1u)
    {
        for (unsigned int at = 0u; at < counts[kind]; at += 1u)
        {
            every[places] = REDDO2D_SKELETON_PLACE(kinds[kind], at);
            places += 1u;
        }
    }
    R2dSkeletonCurvesCfg each = *args;
    each.places = every;
    each.places_count = places;
    return r2d_skeleton_curves_made(&each);
}
