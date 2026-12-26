// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_make_foot.c: the rows of the Dopesheet and the Graph, and the curves that the store of the Graph keeps
#include "skeleton_make.h"

int skeleton_make_active_kept(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    // Explicit cast reads the context as the records that the read of the text got
    const SkeletonMakeCfg *const args = (const SkeletonMakeCfg *)context;
    if (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_BONE)
    {
        return skeleton_read_bone_shown(
            &(SkeletonReadCfg){.state = args->state, .bone = REDDO2D_SKELETON_INDEX(key->target)});
    }
    return !REDDO2D_TIMELINE_ATTACHED(key->timeline) ||
           skeleton_read_setting_on(
               &(SkeletonReadCfg){.state = args->state, .at = R2D_SKELETON_SETTING_SKIN_ATTACHMENTS}) ||
           (key->skin == args->state->tree->skin_plain) ||
           (key->skin == skeleton_read_skin_of(&(SkeletonReadCfg){.state = args->state, .skeleton = skeleton}));
}

int skeleton_make_sheet_key_kept(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    // Explicit cast reads the context as the records that the read of the text got
    const SkeletonMakeCfg *const args = (const SkeletonMakeCfg *)context;
    const Reddo2dDopesheetRow row = {.kind = REDDO2D_DOPESHEET_TIMELINE,
                                     .target = key->target,
                                     .timeline = key->timeline,
                                     .attachment = REDDO2D_NONE};
    const int shown =
        EMBED_CALL(r2d_skeleton_row_set.shows, R2dSkeletonRowSetCfg, .skeleton_read = skeleton,
                   .placed_read = &args->state->row_sets->places[R2D_SKELETON_EDITOR_DOPESHEET], .key_read = key) &&
        skeleton_act_sync_kept(&(SkeletonActCfg){.state = args->state, .skeleton = skeleton, .key_read = key}) &&
        skeleton_make_active_kept(args, skeleton, key);
    return shown && (skeleton_work_filter_passed(&(SkeletonWorkCfg){.state = args->state,
                                                                    .skeleton = skeleton,
                                                                    .sheet = &row,
                                                                    .value_u32 = 0u,
                                                                    .foot = R2D_SKELETON_EDITOR_DOPESHEET}) ||
                     skeleton_work_filter_passed(&(SkeletonWorkCfg){.state = args->state,
                                                                    .skeleton = skeleton,
                                                                    .sheet = &row,
                                                                    .value_u32 = 1u,
                                                                    .foot = R2D_SKELETON_EDITOR_DOPESHEET}));
}

static void skeleton_make_graph(const SkeletonMakeCfg *args, const Reddo2dSkeleton *skeleton)
{
    args->owns->graph->graph_rows = 0u;
    args->owns->graph->graph_key_count = 0u;
    args->owns->graph->graph_point_count = 0u;
    const int graph = (args->owns->graph->tab == R2D_SKELETON_EDITOR_GRAPH) ||
                      skeleton_read_synced(&(SkeletonReadCfg){.state = args->state});
    const unsigned int animation =
        graph ? skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = skeleton})
              : REDDO2D_NONE;
    if (animation == REDDO2D_NONE)
    {
        return;
    }
    // The places of the bones are in the order of their index, and so sorted. A selection of the draw order alone keeps
    // each bone
    const int changed = skeleton_work_row_set_followed(&(SkeletonWorkCfg){
        .state = args->state, .owns = args->owns, .skeleton = skeleton, .foot = R2D_SKELETON_EDITOR_GRAPH});
    const R2dSkeletonRowPlaces *const placed = &args->state->row_sets->places[R2D_SKELETON_EDITOR_GRAPH];
    const int each = placed->count == 0u;
    unsigned int places[REDDO2D_BONES];
    const unsigned int bones = (skeleton->count.bones < REDDO2D_BONES) ? skeleton->count.bones : REDDO2D_BONES;
    for (unsigned int at = 0u; at < bones; at += 1u)
    {
        places[at] = REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, at);
    }
    const R2dSkeletonCurvesCount count = EMBED_CALL(
        r2d_skeleton_curves.made, R2dSkeletonCurvesCfg, .skeleton_read = skeleton, .animation = animation,
        .places = each ? places : placed->places, .places_count = each ? bones : placed->count,
        .ranks_read = placed->ranks,
        .filter =
            skeleton_read_filter_read(&(SkeletonReadCfg){.state = args->state, .foot = R2D_SKELETON_EDITOR_GRAPH}),
        .key_kept = skeleton_make_active_kept, .kept_context = args, .sheet_rows = R2D_SKELETON_EDITOR_SHEET_ROWS,
        .sheet_keys = R2D_SKELETON_EDITOR_SHEET_KEYS, .rows_out = args->owns->graph->graph,
        .keys_out = args->owns->graph->graph_keys, .points_out = args->owns->graph->graph_points,
        .owner = g_skeleton_owner);
    args->owns->graph->graph_rows = count.rows;
    args->owns->graph->graph_key_count = count.keys;
    args->owns->graph->graph_point_count = count.points;
    if (changed)
    {
        skeleton_edit_graph_dots_begun(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .records = count.records, .each = each});
    }
    skeleton_edit_graph_dots_read(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    skeleton_edit_graph_selected(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    skeleton_edit_store_matched(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    // the first row on show is a row with a name
    args->owns->graph->graph_first =
        (args->owns->graph->graph_first < args->owns->graph->graph_rows)
            ? EMBED_CALL(r2d_skeleton_graph_row.stepped, R2dSkeletonGraphRowCfg, .rows = args->owns->graph->graph,
                         .count = args->owns->graph->graph_rows, .at = args->owns->graph->graph_first)
            : 0u;
    // the plot stays under the pointer while a drag of keys holds it
    if (!skeleton_read_curve_held(&(SkeletonReadCfg){.state = args->state}) &&
        !skeleton_read_favor_held(&(SkeletonReadCfg){.state = args->state}) &&
        (args->owns->graph->graph_auto || changed || (args->owns->graph->plot[2] <= 0.0f)))
    {
        skeleton_edit_graph_fitted(&(SkeletonEditCfg){.state = args->state, .owns = args->owns, .selected = 0});
    }
}

void skeleton_make_graph_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    // Explicit cast reads the context as the records that the read of the text got
    const SkeletonMakeCfg *const args = (const SkeletonMakeCfg *)call;
    skeleton_work_row_sets_chosen(&(SkeletonWorkCfg){.state = args->state,
                                                     .owns = args->owns,
                                                     .skeleton = skeleton,
                                                     .nodes_read = (const SkeletonRowNodes *)context});
    skeleton_make_graph(args, skeleton);
}

void skeleton_make_sheet_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    // Explicit cast reads the context as the records that the read of the text got
    const SkeletonMakeCfg *const args = (const SkeletonMakeCfg *)call;
    skeleton_work_row_sets_chosen(&(SkeletonWorkCfg){.state = args->state,
                                                     .owns = args->owns,
                                                     .skeleton = skeleton,
                                                     .nodes_read = (const SkeletonRowNodes *)context});
    skeleton_make_graph(args, skeleton);
    skeleton_act_sync_found(&(SkeletonActCfg){.state = args->state, .owns = args->owns});
    const unsigned int animation =
        skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = skeleton});
    if (animation == REDDO2D_NONE)
    {
        return;
    }
    unsigned int places[R2D_SKELETON_EDITOR_EXPANDED];
    const unsigned int expansions = skeleton_work_sheet_places_found(
        &(SkeletonWorkCfg){.state = args->state, .skeleton = skeleton, .places_out = places});
    skeleton_edit_sheet_target_found(
        &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton});
    Reddo2dDopesheetRow *const rows = g_platform_guard->temporary_buf_alloc(
        (size_t)R2D_SKELETON_EDITOR_SHEET_ROWS * sizeof(Reddo2dDopesheetRow), g_skeleton_owner);
    Reddo2dDopesheetKey *const keys = g_platform_guard->temporary_buf_alloc(
        (size_t)R2D_SKELETON_EDITOR_SHEET_KEYS * sizeof(Reddo2dDopesheetKey), g_skeleton_owner);
    unsigned int rows_count = 0u;
    unsigned int keys_count = 0u;
    if ((rows != NULL) && (keys != NULL))
    {
        (void)EMBED_CALL(
            reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = skeleton, .animation = animation,
            .ranks_read = args->state->row_sets->places[R2D_SKELETON_EDITOR_DOPESHEET].ranks, .expanded = places,
            .expansions = expansions, .rows_out = rows, .rows_room = R2D_SKELETON_EDITOR_SHEET_ROWS, .keys_out = keys,
            .keys_room = R2D_SKELETON_EDITOR_SHEET_KEYS, .rows_count_out = &rows_count, .keys_count_out = &keys_count,
            .owner = g_skeleton_owner, .key_kept = skeleton_make_sheet_key_kept, .kept_context = args);
        skeleton_edit_sheet_rows_put(&(SkeletonEditCfg){.state = args->state,
                                                        .owns = args->owns,
                                                        .skeleton = skeleton,
                                                        .animation = animation,
                                                        .rows = rows,
                                                        .rows_count = rows_count,
                                                        .keys_read = keys,
                                                        .keys_count = keys_count});
        skeleton_edit_sheet_marks_put(
            &(SkeletonEditCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton, .animation = animation});
        skeleton_work_visible_keys(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton, .animation = animation});
        skeleton_work_inherit_keys(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton, .animation = animation});
        skeleton_work_drawn_keys(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton, .animation = animation});
        skeleton_call_event_keys(
            &(SkeletonCallCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton, .animation = animation});
        skeleton_work_separate_read(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .skeleton = skeleton, .animation = animation});
    }
    if (keys != NULL)
    {
        g_platform_guard->buf_release(keys, g_skeleton_owner);
    }
    if (rows != NULL)
    {
        g_platform_guard->buf_release(rows, g_skeleton_owner);
    }
}

// Each curve of the active animation of `skeleton` traced into the curves at `context`, and their rows sorted
static void store_used(const void *call, const Reddo2dSkeleton *skeleton, void *context)
{
    // Explicit cast reads the context as the records that the read of the text got
    const SkeletonMakeCfg *const args = (const SkeletonMakeCfg *)call;
    R2dSkeletonGraphCurves *const curves = (R2dSkeletonGraphCurves *)context;
    const unsigned int animation =
        skeleton_read_animation_found(&(SkeletonReadCfg){.state = args->state, .skeleton = skeleton});
    unsigned int rows = 0u;
    if (animation != REDDO2D_NONE)
    {
        rows = EMBED_CALL(r2d_skeleton_curves.traced, R2dSkeletonCurvesCfg, .skeleton_read = skeleton,
                          .animation = animation,
                          .filter = skeleton_read_filter_read(
                              &(SkeletonReadCfg){.state = args->state, .foot = R2D_SKELETON_EDITOR_GRAPH}),
                          .key_kept = skeleton_make_active_kept, .kept_context = args,
                          .sheet_rows = R2D_SKELETON_EDITOR_SHEET_ROWS, .sheet_keys = R2D_SKELETON_EDITOR_SHEET_KEYS,
                          .rows_out = curves->rows, .keys_out = curves->keys, .points_out = curves->points,
                          .owner = g_skeleton_owner)
                   .rows;
    }
    EMBED_CALL(r2d_skeleton_graph_store.sorted, R2dSkeletonGraphStoreCfg, .curves = curves, .rows_count = rows,
               .owner = g_skeleton_owner);
}

static void skeleton_make_store_curves(const SkeletonMakeCfg *args, R2dSkeletonGraphCurves *curves)
{
    skeleton_text_used(&(SkeletonTextCfg){.key = args->state->editor->key,
                                          .use = skeleton_text_use,
                                          .context = &(SkeletonTextUse){store_used, args, curves}});
}

// The lines of the body of an animation from 1: the first, and the `end` after the last. Both are 0 for none
typedef struct
{
    const char *name;
    unsigned int first;
    unsigned int end;
} StoreBody;

static void store_body_used(const Reddo2dSkeleton *skeleton, void *context)
{
    StoreBody *const body = (StoreBody *)context;
    const unsigned int place =
        EMBED_CALL(reddo2d_skeleton_line.named, Reddo2dSkeletonLineCfg, .skeleton_read = skeleton,
                   .kind = REDDO2D_SKELETON_ANIMATION, .name = body->name);
    if (place != REDDO2D_NONE)
    {
        body->first = skeleton->animations[place].line + 1u;
        body->end = skeleton->animations[place].end_line;
    }
}

// The lines of the body of the active animation put onto `text`, each with its line end, and their places into `body`.
// 1, or 0 where the text does not read
static int store_body_taken(const SkeletonMakeCfg *args, StoreBody *body, PlatformText *text)
{
    const char *const key = args->state->editor->key;
    *body = (StoreBody){.name = args->state->play->span.name};
    if (args->state->play->span.frames != 0u)
    {
        skeleton_text_used(&(SkeletonTextCfg){.key = key, .use = store_body_used, .context = body});
    }
    // the lines of a skeleton count from 1, and those of a document from 0
    const int read =
        (body->first != 0u) &&
        ((body->first == body->end) || EMBED_CALL(document_key.lines_read, DocumentKeyCfg, .key = key,
                                                  .first = (unsigned long long)body->first - 1ULL,
                                                  .last = (unsigned long long)body->end - 2ULL, .out = &text->line));
    if (read && (body->first != body->end))
    {
        mmgr_line_ch(&text->line, '\n');
    }
    return read && mmgr_line_ok(&text->line);
}

// the lines at `from` put in place of those of `to`: 1, or 0 with no room
static int store_text_put(PlatformText *to, const PlatformText *from)
{
    platform_text_reset(to);
    (void)mmgr_line_put_n(&to->line, from->cell, (size_t)platform_text_size(from));
    return mmgr_line_ok(&to->line);
}

int skeleton_make_graph_stored(const SkeletonMakeCfg *args)
{
    GraphStore *const store = args->owns->graph_store;
    skeleton_edit_curve_released(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    if (store->held)
    {
        store->held = 0;
        skeleton_edit_store_matched(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
        return 1;
    }
    if (!store->begun)
    {
        platform_text_begun(&store->text, REDDO2D_FILE_BYTES, platform_owner_place(g_skeleton_owner),
                            PLATFORM_TIER_MOVABLE);
        store->begun = 1;
    }
    platform_text_reset(&store->text);
    StoreBody body;
    if (!store_body_taken(args, &body, &store->text))
    {
        return 0;
    }
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = store->animation, .src = args->state->play->span.name,
               .cap = REDDO2D_CHAIN_BYTES);
    skeleton_make_store_curves(args, &store->curves);
    store->held = 1;
    skeleton_edit_store_matched(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    return 1;
}

int skeleton_make_graph_swapped(const SkeletonMakeCfg *args)
{
    GraphStore *const store = args->owns->graph_store;
    skeleton_edit_curve_released(&(SkeletonEditCfg){.state = args->state, .owns = args->owns});
    if (!store->held || !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = store->animation,
                                    .other = args->state->play->span.name, .cap = REDDO2D_CHAIN_BYTES))
    {
        return 0;
    }
    // The curves and the lines of the body in the text go into temporary cells before the write. The store takes them
    // only where the view takes the write
    R2dSkeletonGraphCurves *const curves =
        g_platform_guard->temporary_buf_alloc(sizeof(R2dSkeletonGraphCurves), g_skeleton_owner);
    PlatformText kept;
    platform_text_begun(&kept, REDDO2D_FILE_BYTES, platform_owner_place(g_skeleton_owner), PLATFORM_TIER_TEMPORARY);
    StoreBody body;
    int taken = (curves != NULL) && (kept.cell != NULL) && store_body_taken(args, &body, &kept);
    if (taken)
    {
        skeleton_make_store_curves(args, curves);
        const ViewInput replaced = {.type = VIEW_REPLACE,
                                    .text = platform_text_bytes(&store->text),
                                    .length = platform_text_size(&store->text),
                                    .from = {(unsigned long long)body.first - 1ULL, 0ULL},
                                    .to = {(unsigned long long)body.end - 1ULL, 0ULL},
                                    .drag = VIEW_DRAG_NONE};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
        taken = (replaced.text != NULL) &&
                (EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->state->editor->key, .input = &replaced,
                            .err_msg = &err_msg) != 0);
        if (taken)
        {
            store->held = store_text_put(&store->text, &kept);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &store->curves, .src = curves,
                       .bytes = sizeof(R2dSkeletonGraphCurves));
        }
    }
    platform_text_ended(&kept);
    if (curves != NULL)
    {
        g_platform_guard->buf_release(curves, g_skeleton_owner);
    }
    if (!taken)
    {
        return 0;
    }
    args->owns->key_picks->selections = 0u;
    job_ring_run(args->state->jobs->ring, args->state->jobs->sheet_read, NULL);
    return 1;
}

int skeleton_make_rows_dragged(const SkeletonMakeCfg *own, const R2dSkeletonEditorCfg *args)
{
    if (own->owns->row_sets->held == REDDO2D_NONE)
    {
        return 0;
    }
    const unsigned int foot = skeleton_read_foot(&(SkeletonReadCfg){.state = own->state});
    const R2dSkeletonFootRowCfg rows = skeleton_read_foot_rows(&(SkeletonReadCfg){.state = own->state});
    const R2dSkeletonFootBones bones = r2d_skeleton_foot_row.bones(&rows);
    unsigned int from = 0u;
    while ((from < bones.count) && (bones.nodes[from] != own->owns->row_sets->held))
    {
        from += 1u;
    }
    if (from >= bones.count)
    {
        return 1;
    }
    // a place in the view is a few hundred rows from the first one, and a place over the names is the first row
    const float place = arith_max_f32((float)bones.first + arith_floor_f32(args->row_place), 0.0f);
    const unsigned int to = EMBED_CALL(r2d_skeleton_row_set.landed, R2dSkeletonRowSetCfg, .nodes_count = bones.count,
                                       .starts_read = bones.starts, .from = from, .row = (unsigned int)place);
    if (to != from)
    {
        R2dSkeletonRowSet *const shown = &own->owns->row_sets->shown[foot];
        EMBED_CALL(r2d_skeleton_row_set.moved, R2dSkeletonRowSetCfg, .rows_read = own->state->tree->tree,
                   .tree_places_read = own->state->tree->tree_places, .rows = own->state->tree->rows,
                   .nodes_read = bones.nodes, .nodes_count = bones.count, .from = from, .to = to, .set = shown);
        // with no lock, the rows follow the selection, and thus the selection takes the order too
        own->owns->row_sets->chosen = own->state->graph->locked[foot] ? own->owns->row_sets->chosen : *shown;
        own->owns->row_sets->held_moved = 1;
        job_ring_run(own->state->jobs->ring, own->state->jobs->foot_read, NULL);
    }
    return 1;
}
