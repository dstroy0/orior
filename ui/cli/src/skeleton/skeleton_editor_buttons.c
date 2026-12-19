// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_buttons.c: the buttons of the Graph that write the keys, as Spine gives them. A curve button gives
// each selected key its curve, and a preset button shapes the handles of each selected key. Each is one step of undo.
//
// Store keeps the body of the active animation and each curve of it. The Graph draws each kept curve behind the same
// curve on show. A second Store lets the store go. Swap puts the kept body in place of the body in the text, as one
// step of undo. The store then keeps the body that Swap replaced, with its curves.
//
// One sort puts the kept curves in the order of the name of their record, their timeline and their curve. Each read
// of the Graph finds the kept curve of each of its curves by a binary search
#include "skeleton_editor_internal.h"

#include "../../../../includes/editor/document.h"
#include "../../../../includes/editor/view.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The curves of a store: the rows, the keys and the points of a trace of each curve, with their counts. Then the
// places of the rows of the curves in their order, and the count of those curves
typedef struct
{
    CliSkeletonGraphRow rows[CLI_SKELETON_GRAPH_ROWS];
    unsigned int rows_count;
    CliSkeletonGraphKey keys[CLI_SKELETON_GRAPH_KEYS];
    unsigned int key_count;
    CliSkeletonGraphPoint points[CLI_SKELETON_GRAPH_POINTS];
    unsigned int point_count;
    unsigned int order[CLI_SKELETON_GRAPH_ROWS];
    unsigned int curves;
} StoreCurves;

// The store of the Graph: the bytes of the kept body and their length, the name of its animation, and its curves.
// Last comes whether the store holds
typedef struct
{
    char text[SKELETON_KEYS_BODY];
    unsigned int length;
    char animation[REDDO2D_CHAIN_BYTES];
    StoreCurves curves;
    int held;
} GraphStore;

static GraphStore s_graph_store;

// The curves that the order of a sort reads. The sort of `memor` gives no context to its order, and so the sort sets
// this first
static const StoreCurves *s_store_sorted;

int cli_skeleton_graph_curved(const CliSkeletonEditorCfg *args)
{
    skeleton_editor_curve_released();
    if (!skeleton_editor_keys_taken())
    {
        return 0;
    }
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    unsigned int curved = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        // a selected key with a curve adds 1, and each other key 0
        curved += (take->entries[at].selected != 0u) &&
                  (unsigned int)EMBED_CALL(reddo2d_dopesheet.curved, Reddo2dDopesheetCfg, .entries = take->entries,
                                           .entries_count = take->count, .entry = at, .curve = args->curve);
    }
    return (curved != 0u) && skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, 0.0, VIEW_DRAG_NONE);
}

int cli_skeleton_graph_shaped(const CliSkeletonEditorCfg *args)
{
    skeleton_editor_curve_released();
    if (!skeleton_editor_keys_taken())
    {
        return 0;
    }
    SkeletonKeysTake *const take = skeleton_editor_keys_take();
    unsigned int shaped = 0u;
    for (unsigned int at = 0u; at < take->count; at += 1u)
    {
        // a selected key with a curve adds 1, and each other key 0
        shaped += (take->entries[at].selected != 0u) && (take->entries[at].curves != 0u);
    }
    return (shaped != 0u) &&
           EMBED_CALL(reddo2d_dopesheet.shaped, Reddo2dDopesheetCfg, .entries = take->entries,
                      .entries_count = take->count, .preset = args->preset, .owner = g_skeleton_owner) &&
           skeleton_editor_keys_written(REDDO2D_DOPESHEET_MOVED, 0.0, VIEW_DRAG_NONE);
}

// the order of two curves: by the name of their record, then by their timeline, then by their curve
static int store_row_compared(const CliSkeletonGraphRow *one, const CliSkeletonGraphRow *other)
{
    const int same =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one->record, .other = other->record, .cap = REDDO2D_CHAIN_BYTES);
    const size_t differs = same ? 0u
                                : EMBED_CALL(cellul.diff, CatenaFinitaCfg, .src = one->record, .other = other->record,
                                             .cap = REDDO2D_CHAIN_BYTES - 1u);
    // the first byte that differs gives the order, and the order takes a byte of a name without its sign
    const int names =
        same ? 0 : (((unsigned char)one->record[differs] < (unsigned char)other->record[differs]) ? -1 : 1);
    const int timelines = (one->timeline < other->timeline) ? -1 : ((one->timeline > other->timeline) ? 1 : 0);
    const int values = (one->value < other->value) ? -1 : ((one->value > other->value) ? 1 : 0);
    return (names != 0) ? names : ((timelines != 0) ? timelines : values);
}

// the order of two places of rows of the curves that the sort reads
static int store_order(const void *left, const void *right)
{
    return store_row_compared(&s_store_sorted->rows[*(const unsigned int *)left],
                              &s_store_sorted->rows[*(const unsigned int *)right]);
}

// Each curve of the active animation of `skeleton` traced into the curves at `context`, and their rows sorted
static void store_used(const Reddo2dSkeleton *skeleton, void *context)
{
    StoreCurves *const curves = (StoreCurves *)context;
    const SkeletonGraphOut out = {curves->rows,       &curves->rows_count, curves->keys,
                                  &curves->key_count, curves->points,      &curves->point_count};
    curves->rows_count = 0u;
    curves->key_count = 0u;
    curves->point_count = 0u;
    const unsigned int animation = skeleton_editor_animation_found(skeleton);
    if (animation != REDDO2D_NONE)
    {
        skeleton_editor_graph_traced(skeleton, animation, &out);
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < curves->rows_count; at += 1u)
    {
        curves->order[count] = at;
        // a row of a curve adds 1, and each other row 0
        count += (unsigned int)(curves->rows[at].kind == REDDO2D_DOPESHEET_TIMELINE);
    }
    curves->curves = count;
    unsigned int scratch[CLI_SKELETON_GRAPH_ROWS];
    s_store_sorted = curves;
    if (count > 1u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = curves->order, .bytes = sizeof(unsigned int),
                         .scratch = scratch, .count = count, .order = store_order);
    }
}

// The text of the view read with the curves at the context of `args` as the use of its skeleton. The context of the
// read is not const, and the use writes the curves alone
static void store_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = store_used, .context = args->context});
}

// each curve of the active animation of the text of the view traced into `curves`
static void store_curves_traced(StoreCurves *curves)
{
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = g_skeleton_editor.key, .each = store_text_read,
                     .context = curves);
}

void skeleton_editor_store_matched(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const GraphStore *const store = &s_graph_store;
    const StoreCurves *const curves = &store->curves;
    const int same = store->held && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = store->animation,
                                               .other = editor->span.name, .cap = REDDO2D_CHAIN_BYTES);
    for (unsigned int at = 0u; at < editor->graph_rows; at += 1u)
    {
        CliSkeletonGraphRow *const row = &editor->graph[at];
        row->stored_first = 0u;
        row->stored_points = 0u;
        unsigned int low = 0u;
        unsigned int high = (same && (row->kind == REDDO2D_DOPESHEET_TIMELINE)) ? curves->curves : 0u;
        while (low < high)
        {
            const unsigned int middle = low + ((high - low) / 2u);
            const CliSkeletonGraphRow *const kept = &curves->rows[curves->order[middle]];
            const int order = store_row_compared(kept, row);
            row->stored_first = (order == 0) ? kept->first_point : row->stored_first;
            row->stored_points = (order == 0) ? kept->points : row->stored_points;
            low = (order < 0) ? (middle + 1u) : ((order == 0) ? high : low);
            high = (order > 0) ? middle : high;
        }
    }
}

const CliSkeletonGraphPoint *skeleton_editor_store_points(void)
{
    return s_graph_store.curves.points;
}

int skeleton_editor_store_held(void)
{
    return s_graph_store.held;
}

int cli_skeleton_graph_stored(const CliSkeletonEditorCfg *args)
{
    (void)args;
    GraphStore *const store = &s_graph_store;
    skeleton_editor_curve_released();
    if (store->held)
    {
        store->held = 0;
        skeleton_editor_store_matched();
        return 1;
    }
    if (!skeleton_editor_keys_whole_taken())
    {
        return 0;
    }
    const SkeletonKeysTake *const take = skeleton_editor_keys_take();
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = store->text, .src = take->text, .bytes = take->length);
    store->length = take->length;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = store->animation, .src = g_skeleton_editor.span.name,
               .cap = REDDO2D_CHAIN_BYTES);
    store_curves_traced(&store->curves);
    store->held = 1;
    skeleton_editor_store_matched();
    return 1;
}

int cli_skeleton_graph_swapped(const CliSkeletonEditorCfg *args)
{
    (void)args;
    SkeletonEditor *const editor = &g_skeleton_editor;
    GraphStore *const store = &s_graph_store;
    skeleton_editor_curve_released();
    const int same = store->held && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = store->animation,
                                               .other = editor->span.name, .cap = REDDO2D_CHAIN_BYTES);
    if (!same || !skeleton_editor_keys_whole_taken())
    {
        return 0;
    }
    const SkeletonKeysTake *const take = skeleton_editor_keys_take();
    // The curves of the body in the text go into a temporary cell before the write. The store takes them, and the
    // body, only where the view takes the write
    StoreCurves *const curves = g_platform_guard->temporary_buf_alloc(sizeof(StoreCurves), g_skeleton_owner);
    char *const kept = g_platform_guard->temporary_buf_alloc((size_t)take->length + 1u, g_skeleton_owner);
    int taken = (curves != NULL) && (kept != NULL);
    if (taken)
    {
        store_curves_traced(curves);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kept, .src = take->text, .bytes = take->length);
        const unsigned long long first = (unsigned long long)take->body.line - 1ULL;
        const ViewInput replaced = {.type = VIEW_REPLACE,
                                    .text = store->text,
                                    .length = store->length,
                                    .from = {first, 0ULL},
                                    .to = {first + take->lines, 0ULL},
                                    .drag = VIEW_DRAG_NONE};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        const unsigned int length = take->length;
        taken = EMBED_CALL(view_input_table.input, ViewInputCfg, .key = editor->key, .input = &replaced,
                           .err_msg = &err_msg) != 0;
        if (taken)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = store->text, .src = kept, .bytes = length);
            store->length = length;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &store->curves, .src = curves, .bytes = sizeof(StoreCurves));
        }
    }
    void *const cells[2] = {kept, curves};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (cells[at] != NULL)
        {
            g_platform_guard->buf_release(cells[at], g_skeleton_owner);
        }
    }
    if (!taken)
    {
        return 0;
    }
    editor->selections = 0u;
    skeleton_editor_sheet_read();
    return 1;
}
