// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_work_keys.c: the changes of the keys of the Dopesheet and the Graph
#include "skeleton_work.h"

Reddo2dSelectBox skeleton_work_box(const SkeletonWorkCfg *args)
{
    return EMBED_CALL(reddo2d_box_select.dragged, Reddo2dBoxSelectCfg, .from = {args->drag_read[0], args->drag_read[1]},
                      .to = {args->drag_read[2], args->drag_read[3]});
}

void skeleton_work_camera_cleared(const SkeletonWorkCfg *args)
{
    args->own_camera->zoom = 0.0f;
    args->own_outline->camera.zoom = 0.0f;
    EMBED_CALL(r2d_skeleton_glide.ended, R2dSkeletonGlideCfg, .glide = args->own_glide);
}

void skeleton_work_camera_followed(const SkeletonWorkCfg *args)
{
    // the place of the box of a args->skeleton is far inside the range of a float
    args->own_camera->left = (float)args->skeleton->x;
    args->own_camera->top = (float)args->skeleton->y;
}

void skeleton_work_camera_put(const SkeletonWorkCfg *args)
{
    const R2dSheetHead *const head = &args->state->editor->head;
    // a frame is a few thousand pixels a side, far inside a float
    const float width = (float)head->width;
    const float height = (float)head->height;
    R2dSkeletonCamera *const camera =
        (args->at == R2D_SKELETON_CAMERA_OUTLINE) ? &args->own_outline->camera : args->own_camera;
    camera->zoom = arith_max_f32(args->zoom, 0.0f);
    camera->x = arith_clamp_f32(args->x, -CAMERA_PAST * width, (1.0f + CAMERA_PAST) * width);
    camera->y = arith_clamp_f32(args->y, -CAMERA_PAST * height, (1.0f + CAMERA_PAST) * height);
}

int skeleton_work_camera_glided(const SkeletonWorkCfg *args)
{
    // the last step ends the glide, and so its camera and its zoom come first
    const unsigned int at = args->own_glide->at;
    const float zoom = args->own_glide->zoom;
    float place[2];
    if (!EMBED_CALL(r2d_skeleton_glide.stepped, R2dSkeletonGlideCfg, .glide = args->own_glide, .now_ms = args->now_ms,
                    .place_out = place))
    {
        return 0;
    }
    skeleton_work_camera_put(&(SkeletonWorkCfg){.state = args->state,
                                                .own_camera = args->own_camera,
                                                .own_outline = args->own_outline,
                                                .at = at,
                                                .zoom = zoom,
                                                .x = place[0],
                                                .y = place[1]});
    return 1;
}

void skeleton_work_curve_drag_begun(const SkeletonWorkCfg *args)
{
    Position cursor = {0ULL, 0ULL};
    const int placed =
        EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = args->state->editor->key, .cursor = &cursor);
    EMBED_CALL(r2d_skeleton_curve_drag.begun, R2dSkeletonCurveDragCfg, .take_read = args->take,
               .drag_out = args->own_curve_drag, .x = args->args->x, .y = args->args->y,
               .cursor = placed ? &cursor : NULL);
}

void skeleton_work_curve_cursor_kept(const SkeletonWorkCfg *args)
{
    const R2dSkeletonCurveDrag *const drag = args->state->curve_drag;
    if (!drag->held || !drag->placed)
    {
        return;
    }
    const unsigned long long row = EMBED_CALL(r2d_skeleton_curve_drag.line, R2dSkeletonCurveDragCfg, .drag = drag,
                                              .take_read = skeleton_work_keys_take(&(SkeletonWorkCfg){
                                                  .state = args->state, .own_keys_take = args->own_keys_take}));
    const ViewInput placed = {.type = VIEW_POSITION, .row = row, .column = drag->cursor_column};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->state->editor->key, .input = &placed,
                     .err_msg = &err_msg);
}

void skeleton_work_favor_based(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    FavorSlider *const favor = args->own_favor;
    favor->count = EMBED_CALL(r2d_skeleton_favor_keys.keyed, R2dSkeletonFavorKeysCfg, .rows = editor->graph,
                              .rows_count = editor->graph_rows, .keys = editor->graph_keys,
                              .store = args->state->graph_store->held ? &args->state->graph_store->curves : NULL,
                              .mode = favor->mode, .keys_out = favor->keys, .owner = g_skeleton_owner);
    favor->place = 0.0f;
    favor->based = favor->count != 0u;
}

void skeleton_work_favor_released(const SkeletonWorkCfg *args)
{
    args->own_favor->held = 0;
    args->own_favor->written = 0;
}

int skeleton_work_filter_passed(const SkeletonWorkCfg *args)
{
    return EMBED_CALL(r2d_skeleton_filter_row.passed, R2dSkeletonFilterRowCfg, .skeleton_read = args->skeleton,
                      .sheet = args->sheet, .value = args->value_u32,
                      .filter =
                          skeleton_read_filter_read(&(SkeletonReadCfg){.state = args->state, .foot = args->foot}));
}

R2dSkeletonTake *skeleton_work_keys_take(const SkeletonWorkCfg *args)
{
    return args->own_keys_take;
}

void skeleton_work_key_states(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const unsigned int bone = skeleton_read_pose_lit_bone(&(SkeletonReadCfg){.state = args->state});
    const int lit = bone != REDDO2D_NONE;
    const unsigned int tools =
        lit ? EMBED_CALL(r2d_skeleton_key_put.tools, R2dSkeletonKeyPutCfg, .changed = editor->changed[bone]) : 0u;
    for (unsigned int tool = 0u; tool < REDDO2D_TOOLS; tool += 1u)
    {
        const int both =
            lit && skeleton_read_mark_held(&(SkeletonReadCfg){
                       .state = args->state,
                       .mark = R2D_SKELETON_BONE_MARK(
                           bone, skeleton_read_place(&(SkeletonReadCfg){.state = args->state}), tool, 0u)});
        // X and Y apart show a key where each of them has one
        const int apart =
            lit &&
            skeleton_read_mark_held(&(SkeletonReadCfg){
                .state = args->state,
                .mark = R2D_SKELETON_BONE_MARK(bone, skeleton_read_place(&(SkeletonReadCfg){.state = args->state}),
                                               tool, 1u)}) &&
            skeleton_read_mark_held(
                &(SkeletonReadCfg){.state = args->state,
                                   .mark = R2D_SKELETON_BONE_MARK(
                                       bone, skeleton_read_place(&(SkeletonReadCfg){.state = args->state}), tool, 2u)});
        const int keyed = both || apart;
        const unsigned int held = keyed ? R2D_SKELETON_EDITOR_KEY_KEYED : R2D_SKELETON_EDITOR_KEY_NONE;
        const unsigned int state = (((tools >> tool) & 1u) != 0u) ? R2D_SKELETON_EDITOR_KEY_CHANGED : held;
        args->states[tool] = lit ? state : R2D_SKELETON_EDITOR_KEY_OFF;
    }
}

unsigned int skeleton_work_sheet_places_found(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < editor->expansions; at += 1u)
    {
        const unsigned int place = EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg,
                                              .skeleton_read = args->skeleton, .name = editor->expanded[at]);
        args->places_out[count] = place;
        // the search finds a name or not, and so it adds 1 or 0
        count += (unsigned int)(place != REDDO2D_NONE);
    }
    unsigned int scratch[R2D_SKELETON_EDITOR_EXPANDED];
    if (count > 1u)
    {
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = args->places_out, .bytes = sizeof(unsigned int),
                         .scratch = scratch, .count = count, .order = r2d_skeleton_sorted.line_order);
    }
    return count;
}

unsigned int skeleton_work_sheet_selected_named(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    return EMBED_CALL(r2d_skeleton_key_mark.selected, R2dSkeletonKeyMarkCfg, .names_read = editor->names,
                      .names = editor->name_count, .lines_read = editor->selection, .lines = editor->selections,
                      .selected_out = args->own_sheet_selected, .owner = g_skeleton_owner);
}

void skeleton_work_sheet_record_put(const SkeletonWorkCfg *args)
{
    const Reddo2dDopesheetRow row = {.kind = (args->target != REDDO2D_NONE) ? REDDO2D_DOPESHEET_RECORD
                                                                            : REDDO2D_DOPESHEET_OVERVIEW,
                                     .target = args->target};
    VerbaLinea line = mmgr_line_over(args->name_out, REDDO2D_CHAIN_BYTES);
    EMBED_CALL(reddo2d_dopesheet_row.whole, Reddo2dDopesheetRowCfg, .skeleton_read = args->skeleton, .row = &row,
               .out = &line);
    (void)mmgr_line_finish(&line);
}

void skeleton_work_timeline_released(const SkeletonWorkCfg *args)
{
    (*args->own_timeline) = (SkeletonTimeline){.hold = R2D_SKELETON_TIMELINE_FREE};
}

unsigned int skeleton_work_timeline_place(const SkeletonWorkCfg *args)
{
    return EMBED_CALL(r2d_skeleton_sheet_view.place, R2dSkeletonSheetViewCfg, .column = args->column,
                      .fine = args->fine, .loops = args->state->timeline->loops,
                      .frames = args->state->editor->span.frames, .most = R2D_SKELETON_FRAMES_MOST);
}

unsigned int skeleton_work_sync_item(const SkeletonWorkCfg *args)
{
    return (args->attachment != REDDO2D_NONE) ? REDDO2D_SKELETON_PLACE(REDDO2D_NODE_ATTACHMENT, args->attachment)
                                              : args->target;
}
