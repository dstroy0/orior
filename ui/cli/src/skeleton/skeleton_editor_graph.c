// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_graph.c: the Graph of the skeleton editor, as Spine shows it beside the Dopesheet. The Graph shows
// the curves of the record whose statement or key holds the cursor of the text. With no such record, it shows the
// curves of each bone. Lock keeps the record on show, or each bone, while the cursor moves (skeleton_editor_rows.c).
// Its rows are the overview, then each record, then each curve of each timeline of the record.
//
// A curve with a set dot shows in the plot. A new record sets the dot of each of its curves. With each bone on show,
// the dots of the first bone alone stay set where more than CLI_SKELETON_GRAPH_FEW bones show. The set dots stay as the
// whole name of their record and their mark. A dot thus keeps its state where the text moves its record.
//
// The Graph reads the text at each new sheet, at each change of the text, and at each move of the cursor to another
// line. The rows and the keys of the Dopesheet go first into temporary cells, and the curves into others. Then each
// goes into the tables of the editor at the frames of the skeleton, and the cells go back
#include "skeleton_editor_internal.h"

#include "../../../../includes/editor/document.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/reddo/reddo2d/graph.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the mark of the curve `value_` of the timeline `timeline_`
#define GRAPH_MARK(timeline_, value_) (((timeline_) << 8u) | (value_))

// the line of the cursor of the view on show, from 1, and 0 where it has none
static unsigned long long graph_cursor_line(void)
{
    Position cursor = {0ULL, 0ULL};
    return EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = g_skeleton_editor.key, .cursor = &cursor)
               ? (cursor.line + 1ULL)
               : 0ULL;
}

// The place of the record of `skeleton` whose statement is at `line`, or whose key in the animation `animation` is at
// `line`. REDDO2D_NONE where none is
static unsigned int graph_target(const Reddo2dSkeleton *skeleton, unsigned int animation, unsigned long long line)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        found = ((unsigned long long)skeleton->bones[at].line == line)
                    ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, at)
                    : found;
    }
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        found = ((unsigned long long)skeleton->slots[at].line == line)
                    ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_SLOT, at)
                    : found;
    }
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        found = ((unsigned long long)skeleton->constraints[at].line == line)
                    ? REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, at)
                    : found;
    }
    const Reddo2dAnimation *const held = &skeleton->animations[animation];
    for (unsigned int at = 0u; at < held->keys; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        found = ((unsigned long long)key->line == line) ? key->target : found;
    }
    return found;
}

// the place among the set dots of the curve `mark` of the record `record`, CLI_SKELETON_GRAPH_SHOWN where none is
static unsigned int graph_shown_at(const char *record, unsigned int mark)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int found = CLI_SKELETON_GRAPH_SHOWN;
    for (unsigned int at = 0u; at < editor->shown_count; at += 1u)
    {
        const int same = (editor->shown_curves[at] == mark) &&
                         EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->shown_records[at], .other = record,
                                    .cap = REDDO2D_CHAIN_BYTES);
        found = same ? at : found;
    }
    return found;
}

void skeleton_editor_graph_dot_put(const CliSkeletonGraphRow *row, int set)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int mark = GRAPH_MARK(row->timeline, row->value);
    const unsigned int at = graph_shown_at(row->record, mark);
    if (!set && (at != CLI_SKELETON_GRAPH_SHOWN))
    {
        // the last dot takes the place of the cleared one, and the order of the dots means nothing
        editor->shown_count -= 1u;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->shown_records[at],
                   .src = editor->shown_records[editor->shown_count], .bytes = REDDO2D_CHAIN_BYTES);
        editor->shown_curves[at] = editor->shown_curves[editor->shown_count];
    }
    if (set && (at == CLI_SKELETON_GRAPH_SHOWN) && (editor->shown_count < CLI_SKELETON_GRAPH_SHOWN))
    {
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->shown_records[editor->shown_count], .src = row->record,
                   .cap = REDDO2D_CHAIN_BYTES);
        editor->shown_curves[editor->shown_count] = mark;
        editor->shown_count += 1u;
    }
}

void skeleton_editor_graph_dots_read(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    unsigned int record = 0u;
    for (unsigned int at = 0u; at < editor->graph_rows; at += 1u)
    {
        CliSkeletonGraphRow *const row = &editor->graph[at];
        const int curve = row->kind == REDDO2D_DOPESHEET_TIMELINE;
        record = (row->kind == REDDO2D_DOPESHEET_RECORD) ? at : record;
        // a search gives a place, and the place of no dot is the room of the dots
        row->shown = curve ? (unsigned int)(graph_shown_at(row->record, GRAPH_MARK(row->timeline, row->value)) !=
                                            CLI_SKELETON_GRAPH_SHOWN)
                           : 0u;
        editor->graph[record].shown |= row->shown;
        editor->graph[0].shown |= row->shown;
    }
}

// The dots of a new record or of each bone turned on. Each curve of the record, or of each of a few bones, turns on.
// With more bones, the curves of the first bone alone turn on
static void graph_dots_begun(unsigned int records)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->shown_count = 0u;
    unsigned int record = 0u;
    for (unsigned int at = 0u; at < editor->graph_rows; at += 1u)
    {
        const CliSkeletonGraphRow *const row = &editor->graph[at];
        // a row of a record adds 1, and another row adds 0
        record += (unsigned int)(row->kind == REDDO2D_DOPESHEET_RECORD);
        const int set = !editor->graph_each || (records <= CLI_SKELETON_GRAPH_FEW) || (record == 1u);
        if ((row->kind == REDDO2D_DOPESHEET_TIMELINE) && set)
        {
            skeleton_editor_graph_dot_put(row, 1);
        }
    }
}

void skeleton_editor_graph_selected(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    for (unsigned int at = 0u; at < editor->graph_key_count; at += 1u)
    {
        // a search gives 1 or 0
        editor->graph_keys[at].selected = (unsigned int)skeleton_editor_key_selected(editor->graph_keys[at].line);
    }
}

// The curve `value` of the row of a timeline `sheet` put as a row of the Graph, with its keys and its points at the
// frames of `skeleton`. The curves go first into `keys` and `points`, cells of the room of the editor. The row goes
// into the tables of `out`. A full table keeps the rows, the keys and the points that fit
typedef struct
{
    const Reddo2dSkeleton *skeleton;
    unsigned int animation;
    const Reddo2dDopesheetRow *sheet;
    const Reddo2dDopesheetKey *sheet_keys;
    const char *record;
    Reddo2dGraphKey *keys;
    Reddo2dGraphPoint *points;
    const SkeletonGraphOut *out;
} GraphCurve;

static void graph_curve_put(const GraphCurve *curve, unsigned int value, unsigned int curves)
{
    const SkeletonGraphOut *const out = curve->out;
    const Reddo2dDopesheetRow *const sheet = curve->sheet;
    const unsigned int room = CLI_SKELETON_GRAPH_KEYS - *out->key_count;
    if ((*out->rows_count >= CLI_SKELETON_GRAPH_ROWS) || (sheet->keys > room))
    {
        return;
    }
    const Reddo2dKey *const first = &curve->skeleton->keys[curve->sheet_keys[sheet->first].key];
    unsigned int points = 0u;
    (void)EMBED_CALL(reddo2d_graph.traced, Reddo2dGraphCfg, .skeleton_read = curve->skeleton,
                     .keys_read = &curve->sheet_keys[sheet->first], .count = sheet->keys, .value = value,
                     .keys_out = curve->keys, .points_out = curve->points,
                     .points_room = CLI_SKELETON_GRAPH_POINTS - *out->point_count, .points_count_out = &points);
    CliSkeletonGraphRow *const row = &out->rows[*out->rows_count];
    *row = (CliSkeletonGraphRow){REDDO2D_DOPESHEET_TIMELINE, 0u,     first->line,     sheet->timeline, value, curves,
                                 *out->point_count,          points, *out->key_count, sheet->keys,     "",    ""};
    VerbaLinea name = mmgr_line_over(row->name, sizeof(row->name));
    (void)mmgr_line_put(&name, EMBED_CALL(reddo2d_skeleton.timeline, Reddo2dSkeletonCfg, .timeline = sheet->timeline));
    const char *const part = EMBED_CALL(reddo2d_graph.name, Reddo2dGraphCfg, .skeleton_read = curve->skeleton,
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
        EMBED_CALL(reddo2d_skeleton.rested, Reddo2dSkeletonCfg, .skeleton_read = curve->skeleton, .key_read = first,
                   .values_out = rest, .setup = (int)setup);
        row->rest[setup] = rest[value];
    }
    // a time of an animation is a few minutes, and its frame is far inside a float
    const float fps = (float)curve->skeleton->fps;
    for (unsigned int at = 0u; at < points; at += 1u)
    {
        out->points[*out->point_count + at] =
            (CliSkeletonGraphPoint){(float)curve->points[at].time * fps, curve->points[at].value};
    }
    for (unsigned int at = 0u; at < sheet->keys; at += 1u)
    {
        const Reddo2dGraphKey *const key = &curve->keys[at];
        out->keys[*out->key_count + at] =
            (CliSkeletonGraphKey){(float)key->time * fps,
                                  key->value,
                                  key->line,
                                  0u,
                                  key->handled,
                                  {key->handles[0] * fps, key->handles[1], key->handles[2] * fps, key->handles[3]},
                                  key->curve,
                                  key->automatic,
                                  key->separate};
    }
    *out->point_count += points;
    *out->key_count += sheet->keys;
    *out->rows_count += 1u;
}

// A row of the overview or of a record put as a row of the Graph, where the room holds it
static void graph_row_put(const Reddo2dSkeleton *skeleton, unsigned int animation, const Reddo2dDopesheetRow *sheet,
                          const SkeletonGraphOut *out)
{
    if (*out->rows_count >= CLI_SKELETON_GRAPH_ROWS)
    {
        return;
    }
    CliSkeletonGraphRow *const row = &out->rows[*out->rows_count];
    *row = (CliSkeletonGraphRow){sheet->kind, 0u, sheet->line, REDDO2D_NONE, 0u, 0u, 0u, 0u, 0u, 0u, "", ""};
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->name,
               .src = EMBED_CALL(reddo2d_dopesheet.name, Reddo2dDopesheetCfg, .skeleton_read = skeleton,
                                 .animation = animation, .row = sheet),
               .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = row->record,
               .src =
                   EMBED_CALL(reddo2d_dopesheet.record, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .row = sheet),
               .cap = REDDO2D_CHAIN_BYTES);
    *out->rows_count += 1u;
}

// Each row of the Dopesheet of an expanded record put into the Graph: the overview, each expanded record, and each
// curve of its timelines. The answer is the count of the records
static unsigned int graph_rows_put(const GraphCurve *curve, const Reddo2dDopesheetRow *rows, unsigned int count)
{
    unsigned int records = 0u;
    int expanded = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dDopesheetRow *const sheet = &rows[at];
        expanded = (sheet->kind == REDDO2D_DOPESHEET_RECORD) ? (sheet->expanded != 0u) : expanded;
        if ((sheet->kind == REDDO2D_DOPESHEET_OVERVIEW) || ((sheet->kind == REDDO2D_DOPESHEET_RECORD) && expanded))
        {
            graph_row_put(curve->skeleton, curve->animation, sheet, curve->out);
            // a row of a record adds 1, and the overview adds 0
            records += (unsigned int)(sheet->kind == REDDO2D_DOPESHEET_RECORD);
            continue;
        }
        if ((sheet->kind != REDDO2D_DOPESHEET_TIMELINE) || !expanded)
        {
            continue;
        }
        const unsigned int curves =
            EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = curve->skeleton,
                       .key_read = &curve->skeleton->keys[curve->sheet_keys[sheet->first].key]);
        const GraphCurve put = {
            curve->skeleton,
            curve->animation,
            sheet,
            curve->sheet_keys,
            EMBED_CALL(reddo2d_dopesheet.record, Reddo2dDopesheetCfg, .skeleton_read = curve->skeleton, .row = sheet),
            curve->keys,
            curve->points,
            curve->out};
        for (unsigned int value = 0u; value < curves; value += 1u)
        {
            if (skeleton_editor_filter_passed(curve->skeleton, sheet, value))
            {
                graph_curve_put(&put, value, curves);
            }
        }
    }
    return records;
}

// The rows of the Dopesheet with the records of `places` expanded, put into the tables of `out`. Temporary cells at
// the bounds of the editor hold them first. The answer is the count of the records, and 0 where a cell is not there
static unsigned int graph_curves_made(const Reddo2dSkeleton *skeleton, unsigned int animation,
                                      const unsigned int *places, unsigned int expansions, const SkeletonGraphOut *out)
{
    Reddo2dDopesheetRow *const rows = g_platform_guard->temporary_buf_alloc(
        (size_t)CLI_SKELETON_EDITOR_SHEET_ROWS * sizeof(Reddo2dDopesheetRow), g_skeleton_owner);
    Reddo2dDopesheetKey *const sheet_keys = g_platform_guard->temporary_buf_alloc(
        (size_t)CLI_SKELETON_EDITOR_SHEET_KEYS * sizeof(Reddo2dDopesheetKey), g_skeleton_owner);
    Reddo2dGraphKey *const keys = g_platform_guard->temporary_buf_alloc(
        (size_t)CLI_SKELETON_GRAPH_KEYS * sizeof(Reddo2dGraphKey), g_skeleton_owner);
    Reddo2dGraphPoint *const points = g_platform_guard->temporary_buf_alloc(
        (size_t)CLI_SKELETON_GRAPH_POINTS * sizeof(Reddo2dGraphPoint), g_skeleton_owner);
    unsigned int records = 0u;
    if ((rows != NULL) && (sheet_keys != NULL) && (keys != NULL) && (points != NULL))
    {
        unsigned int rows_count = 0u;
        unsigned int keys_count = 0u;
        (void)EMBED_CALL(reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = animation,
                         .expanded = places, .expansions = expansions, .rows_out = rows,
                         .rows_room = CLI_SKELETON_EDITOR_SHEET_ROWS, .keys_out = sheet_keys,
                         .keys_room = CLI_SKELETON_EDITOR_SHEET_KEYS, .rows_count_out = &rows_count,
                         .keys_count_out = &keys_count, .owner = g_skeleton_owner);
        const GraphCurve curve = {skeleton, animation, NULL, sheet_keys, "", keys, points, out};
        records = graph_rows_put(&curve, rows, rows_count);
    }
    void *const cells[4] = {points, keys, sheet_keys, rows};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (cells[at] != NULL)
        {
            g_platform_guard->buf_release(cells[at], g_skeleton_owner);
        }
    }
    return records;
}

void skeleton_editor_graph_made(const Reddo2dSkeleton *skeleton)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->graph_rows = 0u;
    editor->graph_key_count = 0u;
    editor->graph_point_count = 0u;
    const unsigned int animation =
        (editor->tab == CLI_SKELETON_EDITOR_GRAPH) ? skeleton_editor_animation_found(skeleton) : REDDO2D_NONE;
    if (animation == REDDO2D_NONE)
    {
        return;
    }
    editor->graph_line = graph_cursor_line();
    // a lock keeps the record of its name, and each bone where no thing has the name now
    const unsigned int kept = (editor->graph_each || (editor->graph_record[0] == '\0'))
                                  ? REDDO2D_NONE
                                  : EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                               .name = editor->graph_record);
    const unsigned int target = editor->graph_locked ? kept : graph_target(skeleton, animation, editor->graph_line);
    // the places of the bones are in the order of their index, and so sorted
    unsigned int places[REDDO2D_BONES];
    const unsigned int bones = (skeleton->count.bones < REDDO2D_BONES) ? skeleton->count.bones : REDDO2D_BONES;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        places[at] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, at);
    }
    places[0] = (target != REDDO2D_NONE) ? target : places[0];
    const SkeletonGraphOut out = {editor->graph,        &editor->graph_rows,
                                  editor->graph_keys,   &editor->graph_key_count,
                                  editor->graph_points, &editor->graph_point_count};
    const unsigned int records =
        graph_curves_made(skeleton, animation, places, (target != REDDO2D_NONE) ? 1u : bones, &out);
    const Reddo2dDopesheetRow lit = {REDDO2D_DOPESHEET_RECORD, target, REDDO2D_NONE, 0u, 0u, 0u, 0u};
    const char *const record = (target != REDDO2D_NONE) ? EMBED_CALL(reddo2d_dopesheet.record, Reddo2dDopesheetCfg,
                                                                     .skeleton_read = skeleton, .row = &lit)
                                                        : "";
    const int each = target == REDDO2D_NONE;
    const int changed =
        (each != editor->graph_each) || !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = editor->graph_record,
                                                    .other = record, .cap = REDDO2D_CHAIN_BYTES);
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->graph_record, .src = record, .cap = REDDO2D_CHAIN_BYTES);
    editor->graph_each = each;
    if (changed)
    {
        graph_dots_begun(records);
    }
    skeleton_editor_graph_dots_read();
    skeleton_editor_graph_selected();
    skeleton_editor_store_matched();
    editor->graph_first = (editor->graph_first < editor->graph_rows) ? editor->graph_first : 0u;
    // the plot stays under the pointer while a drag of keys holds it
    if (!skeleton_editor_curve_held() && !skeleton_editor_favor_held() &&
        (editor->graph_auto || changed || (editor->plot[2] <= 0.0f)))
    {
        skeleton_editor_graph_fitted(0);
    }
}

void skeleton_editor_graph_traced(const Reddo2dSkeleton *skeleton, unsigned int animation, const SkeletonGraphOut *out)
{
    *out->rows_count = 0u;
    *out->key_count = 0u;
    *out->point_count = 0u;
    // the places of the bones, the slots and the constraints, in the order of their kind and index, and so sorted
    static unsigned int s_places[REDDO2D_BONES + REDDO2D_SLOTS + REDDO2D_CONSTRAINTS];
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
            s_places[places] = REDDO2D_SKELETON_PLACE(kinds[kind], at);
            places += 1u;
        }
    }
    (void)graph_curves_made(skeleton, animation, s_places, places, out);
}

static void graph_used(const Reddo2dSkeleton *skeleton, void *context)
{
    (void)context;
    skeleton_editor_graph_made(skeleton);
}

static void graph_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = graph_used, .context = NULL});
}

void skeleton_editor_graph_read(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    editor->graph_rows = 0u;
    editor->graph_key_count = 0u;
    editor->graph_point_count = 0u;
    editor->graph_line = graph_cursor_line();
    if ((editor->tab == CLI_SKELETON_EDITOR_GRAPH) && (editor->span.frames != 0u))
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = graph_text_read,
                         .context = NULL);
    }
}

int skeleton_editor_graph_followed(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    if ((editor->tab != CLI_SKELETON_EDITOR_GRAPH) || (editor->span.frames == 0u) || editor->graph_locked ||
        (graph_cursor_line() == editor->graph_line))
    {
        return 0;
    }
    skeleton_editor_graph_read();
    return 1;
}
