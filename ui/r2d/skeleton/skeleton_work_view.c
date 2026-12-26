// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_work_view.c: the changes of the view and its fields
#include "skeleton_work.h"

int skeleton_work_line_written(const SkeletonWorkCfg *args)
{
    R2dSkeletonChangeLine write = {.values = args->values, .changed = args->changed_u32, .line = args->line_u64};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->key, .each = r2d_skeleton_change.stated,
                     .context = &write);
    if (!write.differs)
    {
        return 0;
    }
    const ViewInput replaced = {.type = VIEW_REPLACE,
                                .text = write.put,
                                .length = write.length,
                                .from = {args->line_u64, 0ULL},
                                .to = {args->line_u64, write.units},
                                .drag = args->drag};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    return EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &replaced,
                      .err_msg = &err_msg) != 0;
}

void skeleton_work_cursor_hold(const SkeletonWorkCfg *args)
{
    (*args->own_cursor_held) = 0;
    (*args->own_cursor_line) =
        args->held_i32 ? skeleton_read_cursor_line(&(SkeletonReadCfg){.state = args->state}) : 0ULL;
    (*args->own_cursor_held) = args->held_i32;
}

void skeleton_work_wire_kept(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_wire.kept, R2dSkeletonWireCfg, .skeleton_read = args->skeleton, .attachment = args->at,
               .wires_out = args->own_wires);
}

void skeleton_work_wires_read(const SkeletonWorkCfg *args)
{
    skeleton_work_ghosts_read(
        &(SkeletonWorkCfg){.state = args->state, .own_ghosts = args->own_ghosts, .skeleton = args->skeleton});
    args->own_wires->count = 0u;
    args->own_wires->places = 0u;
    if (args->selected != REDDO2D_NONE)
    {
        skeleton_work_wire_kept(&(SkeletonWorkCfg){
            .state = args->state, .own_wires = args->own_wires, .skeleton = args->skeleton, .at = args->selected});
    }
    for (unsigned int at = 0u; at < args->skeleton->count.attachments; at += 1u)
    {
        const int picked = skeleton_read_slot_picked(&(SkeletonReadCfg){
            .state = args->state,
            .slot = skeleton_work_attachment_slot(&(SkeletonWorkCfg){.state = args->state, .attachment = at})});
        if ((at != args->selected) &&
            (picked || (args->skeleton->attachments[at].value[REDDO2D_ATTACHMENT_WIREFRAME] != 0.0)))
        {
            skeleton_work_wire_kept(&(SkeletonWorkCfg){
                .state = args->state, .own_wires = args->own_wires, .skeleton = args->skeleton, .at = at});
        }
    }
}

unsigned int skeleton_work_wire_shared(const SkeletonWorkCfg *args)
{
    return EMBED_CALL(r2d_skeleton_wire.shared, R2dSkeletonWireCfg, .wires_read = args->state->wires,
                      .attachment = args->attachment);
}

unsigned int *skeleton_work_trace_setting(const SkeletonWorkCfg *args)
{
    Reddo2dEditTrace *const trace = &args->own_mesh_edit->trace;
    unsigned int *const settings[R2D_SKELETON_TRACE_SETTINGS] = {&trace->detail, &trace->concavity, &trace->refinement,
                                                                 &trace->alpha, &trace->padding};
    return settings[args->at];
}

unsigned int skeleton_work_tags_read(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    *args->tags_out = args->own_options_tags;
    const int boned = skeleton_read_option_on(&(SkeletonReadCfg){
        .state = args->state, .kind = R2D_SKELETON_OPTION_BONES, .column = R2D_SKELETON_OPTION_NAME});
    const int named =
        skeleton_read_option_on(&(SkeletonReadCfg){
            .state = args->state, .kind = R2D_SKELETON_OPTION_IMAGES, .column = R2D_SKELETON_OPTION_NAME}) ||
        skeleton_read_option_on(&(SkeletonReadCfg){
            .state = args->state, .kind = R2D_SKELETON_OPTION_OTHERS, .column = R2D_SKELETON_OPTION_NAME});
    if (!args->state->viewport->framed)
    {
        return 0u;
    }
    // the outline of each `slot` on show, from 1, and 0 for none
    unsigned int outline_of[REDDO2D_SLOTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = outline_of, .val = 0, .bytes = sizeof(outline_of));
    for (unsigned int at = 0u; named && (at < args->state->viewport->outline_count); at += 1u)
    {
        const Reddo2dBakeOutline *const outline = &args->state->viewport->outlines[at];
        const int tagged =
            (outline->slot < REDDO2D_SLOTS) && (outline->attachment != REDDO2D_NONE) && (outline->count != 0u) &&
            skeleton_read_option_on(&(SkeletonReadCfg){
                .state = args->state,
                .kind = skeleton_read_option_kind(&(SkeletonReadCfg){.state = args->state, .type = outline->type}),
                .column = R2D_SKELETON_OPTION_NAME});
        if (tagged)
        {
            outline_of[outline->slot] = at + 1u;
        }
    }
    unsigned int count = 0u;
    for (unsigned int row = 0u; (row < args->state->tree->rows) && (count < OPTIONS_TAGS); row += 1u)
    {
        const unsigned int kind = args->state->tree->tree[row].kind;
        const unsigned int place = args->state->tree->tree_places[row];
        // a bone with its own Name on has its tag also while the option is off
        if ((kind == REDDO2D_TREE_BONE) &&
            (boned || skeleton_read_bone_named(&(SkeletonReadCfg){.state = args->state, .bone = place})) &&
            (place < editor->head.bones) &&
            skeleton_read_bone_viewed(&(SkeletonReadCfg){.state = args->state, .bone = place}))
        {
            const Reddo2dBakeBone *const bone = &args->state->viewport->bones[place];
            args->own_options_tags[count] =
                (R2dSkeletonTag){.row = row, .x = (bone->x0 + bone->x1) * 0.5f, .y = (bone->y0 + bone->y1) * 0.5f};
            count += 1u;
        }
        const unsigned int slot =
            (named && (kind == REDDO2D_TREE_ATTACHMENT))
                ? skeleton_work_attachment_slot(&(SkeletonWorkCfg){.state = args->state, .attachment = place})
                : REDDO2D_NONE;
        if ((slot < REDDO2D_SLOTS) && (outline_of[slot] != 0u))
        {
            float middle[2];
            EMBED_CALL(r2d_skeleton_frame_outline.middle, R2dSkeletonFrameOutlineCfg,
                       .outline_read = &args->state->viewport->outlines[outline_of[slot] - 1u], .places_read = args->state->viewport->outline_places,
                       .middle_out = middle);
            args->own_options_tags[count] = (R2dSkeletonTag){.row = row, .x = middle[0], .y = middle[1]};
            // one tag for each `slot`
            outline_of[slot] = 0u;
            count += 1u;
        }
    }
    return count;
}

void skeleton_work_cursor_placed(const SkeletonWorkCfg *args)
{
    // the lines of a skeleton count from 1, and the lines of the view from 0
    const ViewInput placed = {.type = VIEW_POSITION, .row = args->line_u64 - 1ULL, .column = 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = mmgr_line_over(why, sizeof(why));
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &placed, .err_msg = &err_msg);
}
