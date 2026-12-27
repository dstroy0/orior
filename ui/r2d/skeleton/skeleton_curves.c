// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_curves.c: the rows, the keys and the points of the curves of the Graph, made from an animation of the
// skeleton
#include "skeleton_curves.h"

#include "../../../includes/platform/platform.h"
#include "../../../includes/platform/platform_pool.h"
#include "../../../includes/reddo/reddo2d/dopesheet_row.h"
#include "../../../includes/text/text.h"
#include "skeleton_key_type.h"

#include "cellularum_laboro/cellularum_laboro.h"

// The curves of the row of a timeline `sheet`, with the keys of the Dopesheet. The curves go first into `keys` and
// `points`, cells of the room of the Graph. The counts of the tables go into `count`
typedef struct
{
    const R2dSkeletonCurvesCfg *args;
    const Reddo2dDopesheetRow *sheet;
    const Reddo2dDopesheetKey *sheet_keys;
    Reddo2dGraphKey *keys;
    Reddo2dGraphPoint *points;
    R2dSkeletonCurvesCount *count;
} GraphCurve;

// The words of the row `sheet` into `row`, with the name `part` of one curve, and its item
static void graph_words_put(const R2dSkeletonCurvesCfg *args, const Reddo2dDopesheetRow *sheet, const char *part,
                            R2dSkeletonGraphRow *row)
{
    VerbaLinea name = mmgr_line_over(row->name, EMBED_SIZEOF(row->name));
    EMBED_CALL(reddo2d_dopesheet_row.named, Reddo2dDopesheetRowCfg, .skeleton_read = args->skeleton_read,
               .animation = args->animation, .row = sheet, .part = part, .out = &name);
    VerbaLinea record = mmgr_line_over(row->record, EMBED_SIZEOF(row->record));
    EMBED_CALL(reddo2d_dopesheet_row.whole, Reddo2dDopesheetRowCfg, .skeleton_read = args->skeleton_read, .row = sheet,
               .out = &record);
    // a text with no room ends empty
    (void)mmgr_line_finish(&name);
    (void)mmgr_line_finish(&record);
    row->target = sheet->target;
    row->attachment = sheet->attachment;
    row->item = EMBED_CALL(reddo2d_dopesheet_row.line, Reddo2dDopesheetRowCfg, .skeleton_read = args->skeleton_read,
                           .row = sheet);
    row->type = EMBED_CALL(r2d_skeleton_key_type.row, R2dSkeletonKeyTypeCfg, .skeleton_read = args->skeleton_read,
                           .kind = sheet->kind, .timeline = sheet->timeline, .target = sheet->target);
}

// The curve `value` of the row of `curve` put as a row of the Graph, with its keys and its points at the frames of the
// skeleton. `part` is its place among the curves on show of its property, and `single` is 1 where a filter leaves it
// alone there. The name of the property takes the word of a curve that a filter leaves alone. A property with 0
// `curves` puts its row with no key. A full table keeps the rows, the keys and the points that fit
static void graph_curve_put(const GraphCurve *curve, unsigned int value, unsigned int curves, unsigned int part,
                            int single)
{
    const R2dSkeletonCurvesCfg *const args = curve->args;
    R2dSkeletonCurvesCount *const count = curve->count;
    const Reddo2dDopesheetRow *const sheet = curve->sheet;
    const unsigned int room = R2D_SKELETON_GRAPH_KEYS - count->keys;
    const unsigned int keys = (curves != 0u) ? sheet->keys : 0u;
    if ((count->rows >= R2D_SKELETON_GRAPH_ROWS) || (keys > room))
    {
        return;
    }
    const Reddo2dKey *const first = &args->skeleton_read->keys[curve->sheet_keys[sheet->first].key];
    unsigned int points = 0u;
    if (curves != 0u)
    {
        (void)EMBED_CALL(reddo2d_graph.traced, Reddo2dGraphCfg, .skeleton_read = args->skeleton_read,
                         .keys_read = &curve->sheet_keys[sheet->first], .count = keys, .value = value,
                         .keys_out = curve->keys, .points_out = curve->points,
                         .points_room = R2D_SKELETON_GRAPH_POINTS - count->points, .points_count_out = &points);
    }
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
                                 keys,
                                 "",
                                 "",
                                 .part = part};
    graph_words_put(args, sheet,
                    single ? EMBED_CALL(reddo2d_graph.name, Reddo2dGraphCfg, .skeleton_read = args->skeleton_read,
                                        .key_read = first, .value = value)
                           : EMBED_NULL,
                    row);
    for (unsigned int setup = 0u; (curves != 0u) && (setup < 2u); setup += 1u)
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
    for (unsigned int at = 0u; at < keys; at += 1u)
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
    count->keys += keys;
    count->rows += 1u;
}

// The timeline of the record `sheet` where it has one alone, as an event and the draw order have. REDDO2D_NONE for the
// record of a bone and for each other row
static unsigned int graph_record_timeline(const R2dSkeletonCurvesCfg *args, const Reddo2dDopesheetRow *sheet)
{
    const unsigned int type =
        (sheet->kind == REDDO2D_DOPESHEET_RECORD)
            ? EMBED_CALL(r2d_skeleton_key_type.row, R2dSkeletonKeyTypeCfg, .skeleton_read = args->skeleton_read,
                         .kind = sheet->kind, .timeline = sheet->timeline, .target = sheet->target)
            : R2D_SKELETON_KEY_MIXED;
    return (type == R2D_SKELETON_KEY_EVENT)       ? REDDO2D_TIMELINE_EVENT
           : (type == R2D_SKELETON_KEY_DRAWORDER) ? REDDO2D_TIMELINE_DRAWORDER
                                                  : REDDO2D_NONE;
}

// The curves of the timeline of the row of `curve` that the filter shows, each put as a row
static void graph_property_put(const GraphCurve *curve)
{
    const Reddo2dSkeleton *const skeleton = curve->args->skeleton_read;
    const unsigned int curves = EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                           .key_read = &skeleton->keys[curve->sheet_keys[curve->sheet->first].key]);
    // a property with no curve has one row
    const unsigned int rows = (curves != 0u) ? curves : 1u;
    unsigned int passed = 0u;
    // the first pass counts the curves that the filter shows, and the second one puts each
    for (unsigned int put = 0u; put < 2u; put += 1u)
    {
        unsigned int part = 0u;
        for (unsigned int value = 0u; value < rows; value += 1u)
        {
            const int kept =
                EMBED_CALL(r2d_skeleton_filter_row.passed, R2dSkeletonFilterRowCfg, .skeleton_read = skeleton,
                           .sheet = curve->sheet, .value = value, .filter = curve->args->filter);
            if (kept && (put != 0u))
            {
                graph_curve_put(curve, value, curves, part, (passed == 1u) && (curves > 1u));
            }
            part += kept ? 1u : 0u;
        }
        passed = part;
    }
}

// A row of the overview or of a record put as a row of the Graph, where the room holds it. `timeline` is the timeline
// of a record that has one alone, and else REDDO2D_NONE
static void graph_row_put(const R2dSkeletonCurvesCfg *args, const Reddo2dDopesheetRow *sheet, unsigned int timeline,
                          R2dSkeletonCurvesCount *count)
{
    if (count->rows >= R2D_SKELETON_GRAPH_ROWS)
    {
        return;
    }
    R2dSkeletonGraphRow *const row = &args->rows_out[count->rows];
    *row = (R2dSkeletonGraphRow){sheet->kind, 0u, sheet->line, timeline, 0u, 0u, 0u, 0u, 0u, 0u, "", ""};
    graph_words_put(args, sheet, EMBED_NULL, row);
    count->rows += 1u;
}

// Each row of the Dopesheet of an expanded record put into the Graph: the overview, each expanded record, and each
// curve of its timelines. The record of an event and that of the draw order do not expand, and the filter shows them
static void graph_rows_put(const GraphCurve *curve, const Reddo2dDopesheetRow *rows, unsigned int count)
{
    const Reddo2dSkeleton *const skeleton = curve->args->skeleton_read;
    int expanded = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dDopesheetRow *const sheet = &rows[at];
        expanded = (sheet->kind == REDDO2D_DOPESHEET_RECORD) ? (sheet->expanded != 0u) : expanded;
        const unsigned int timeline = graph_record_timeline(curve->args, sheet);
        Reddo2dDopesheetRow timed = *sheet;
        timed.timeline = timeline;
        const int single = (timeline != REDDO2D_NONE) &&
                           EMBED_CALL(r2d_skeleton_filter_row.passed, R2dSkeletonFilterRowCfg,
                                      .skeleton_read = skeleton, .sheet = &timed, .filter = curve->args->filter);
        const int bone = (sheet->kind == REDDO2D_DOPESHEET_RECORD) && expanded;
        if ((sheet->kind == REDDO2D_DOPESHEET_OVERVIEW) || bone || single)
        {
            graph_row_put(curve->args, sheet, timeline, curve->count);
            // a row of a bone adds 1, and each other row adds 0
            curve->count->records += bone ? 1u : 0u;
        }
        if ((sheet->kind == REDDO2D_DOPESHEET_TIMELINE) && expanded)
        {
            GraphCurve put = *curve;
            put.sheet = sheet;
            graph_property_put(&put);
        }
    }
}

R2dSkeletonCurvesCount r2d_skeleton_curves_made(const R2dSkeletonCurvesCfg *args)
{
    Reddo2dDopesheetRow *const rows = g_platform_guard->temporary_buf_alloc(
        (embed_word)args->sheet_rows * EMBED_SIZEOF(Reddo2dDopesheetRow), args->owner);
    Reddo2dDopesheetKey *const sheet_keys = g_platform_guard->temporary_buf_alloc(
        (embed_word)args->sheet_keys * EMBED_SIZEOF(Reddo2dDopesheetKey), args->owner);
    Reddo2dGraphKey *const keys = g_platform_guard->temporary_buf_alloc(
        (embed_word)R2D_SKELETON_GRAPH_KEYS * EMBED_SIZEOF(Reddo2dGraphKey), args->owner);
    Reddo2dGraphPoint *const points = g_platform_guard->temporary_buf_alloc(
        (embed_word)R2D_SKELETON_GRAPH_POINTS * EMBED_SIZEOF(Reddo2dGraphPoint), args->owner);
    R2dSkeletonCurvesCount count = {0u, 0u, 0u, 0u};
    if ((rows != EMBED_NULL) && (sheet_keys != EMBED_NULL) && (keys != EMBED_NULL) && (points != EMBED_NULL))
    {
        unsigned int rows_count = 0u;
        unsigned int keys_count = 0u;
        (void)EMBED_CALL(reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = args->skeleton_read,
                         .animation = args->animation, .ranks_read = args->ranks_read, .expanded = args->places,
                         .expansions = args->places_count, .rows_out = rows, .rows_room = args->sheet_rows,
                         .keys_out = sheet_keys, .keys_room = args->sheet_keys, .rows_count_out = &rows_count,
                         .keys_count_out = &keys_count, .owner = args->owner, .key_kept = args->key_kept,
                         .kept_context = args->kept_context);
        const GraphCurve curve = {args, EMBED_NULL, sheet_keys, keys, points, &count};
        graph_rows_put(&curve, rows, rows_count);
    }
    void *const cells[4] = {points, keys, sheet_keys, rows};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cells[at] != EMBED_NULL)
        {
            g_platform_guard->buf_release(cells[at], args->owner);
        }
    }
    return count;
}

R2dSkeletonCurvesCount r2d_skeleton_curves_traced(const R2dSkeletonCurvesCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    // the places of the bones are in the order of their index, and so sorted
    unsigned int every[REDDO2D_BONES];
    const unsigned int places = (skeleton->count.bones < REDDO2D_BONES) ? skeleton->count.bones : REDDO2D_BONES;
    for (unsigned int at = 0u; at < places; at += 1u)
    {
        every[at] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, at);
    }
    R2dSkeletonCurvesCfg each = *args;
    each.places = every;
    each.places_count = places;
    return r2d_skeleton_curves_made(&each);
}
