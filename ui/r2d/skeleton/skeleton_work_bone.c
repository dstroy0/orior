// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_work_bone.c: the changes of the bones, their tools and their numbers
#include "skeleton_work.h"

void skeleton_work_bone_values_kept(const SkeletonWorkCfg *args)
{
    for (unsigned int at = 0u; at < args->pose_out->skeleton->count.bones; at += 1u)
    {
        args->owns->bone->local[at] =
            args->owns->bone->kept ? args->owns->bone->local[at] : args->pose_out->bones[at].local;
        args->pose_out->bones[at].local = args->owns->bone->local[at];
    }
    args->owns->bone->kept = 1;
}

void skeleton_work_bone_begun(const SkeletonWorkCfg *args)
{
    args->owns->bone->held = args->held;
    args->owns->bone->from[0] = args->args->x;
    args->owns->bone->from[1] = args->args->y;
    args->owns->bone->moved = 0;
    args->owns->bone->written = 0;
    args->owns->bone->kept = 0;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->owns->bone->touched, .val = 0,
               .bytes = sizeof(args->owns->bone->touched));
}

const float *skeleton_work_bone_tip(const SkeletonWorkCfg *args)
{
    // each read finds the tip again, and thus the mark follows the bone and the tool
    const int seeks = (args->owns->bone->pointer.at != 0u) && (args->owns->bone->held == BONE_NONE);
    const unsigned int bone =
        seeks ? skeleton_read_bone_tipped(&(SkeletonReadCfg){.state = args->state, .args = &args->owns->bone->pointer})
              : REDDO2D_NONE;
    if (bone == REDDO2D_NONE)
    {
        return NULL;
    }
    args->owns->bone->tip[0] = args->state->viewport->bones[bone].x1;
    args->owns->bone->tip[1] = args->state->viewport->bones[bone].y1;
    return args->owns->bone->tip;
}

void skeleton_work_bone_released(const SkeletonWorkCfg *args)
{
    args->owns->bone->held = BONE_NONE;
}

void skeleton_work_bone_color_released(const SkeletonWorkCfg *args)
{
    args->owns->color->held = REDDO2D_NONE;
}

void skeleton_work_bone_keys_read(const SkeletonWorkCfg *args)
{
    (*args->owns->bone_keys_count) = args->skeleton->count.bones;
    EMBED_CALL(r2d_skeleton_bone_fact.read, R2dSkeletonBoneFactCfg, .skeleton_read = args->skeleton,
               .facts_out = args->owns->bone_keys, .looks_out = args->owns->bone_looks);
}

const char *skeleton_work_bone_length_text(const SkeletonWorkCfg *args)
{
    const unsigned int lead = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state});
    if ((lead == REDDO2D_NONE) || (args->state->editor->mode != R2D_SKELETON_EDITOR_SETUP))
    {
        return NULL;
    }
    EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = args->state->bone_keys[lead].length,
               .places = BONE_KEYS_PLACES, .text_out = args->owns->bone_length);
    return args->owns->bone_length;
}

void skeleton_work_bone_keys_shown(const SkeletonWorkCfg *args)
{
    const unsigned int lead = skeleton_read_bone_lead(&(SkeletonReadCfg){.state = args->state});
    *args->shown_out = (R2dSkeletonBoneShown){.length = NULL};
    // a picked `slot` shows its own properties
    if ((lead == REDDO2D_NONE) || (args->state->picked->slot_picked != REDDO2D_NONE))
    {
        return;
    }
    const R2dSkeletonBoneFact *const read = &args->state->bone_keys[lead];
    const unsigned int checks = EMBED_CALL(reddo2d_edit_bone.checks, Reddo2dEditCfg,
                                           .options = skeleton_read_inherit_shown(&(SkeletonReadCfg){
                                               .state = args->state, .bone = lead, .setup = read->inherit}));
    const int setup = args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP;
    const int inherited =
        (setup || skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state})) && !read->bound;
    const unsigned int inherits = (1u << R2D_SKELETON_BONE_CHECKS) - 1u;
    const int reflects = (checks & (REDDO2D_EDIT_ROTATION | REDDO2D_EDIT_SCALE)) == REDDO2D_EDIT_ROTATION;
    args->shown_out->offered = 1;
    // the bits of the checks of Inherit are the first bits of the properties, in the same order
    args->shown_out->on = checks | (read->named ? (1u << R2D_SKELETON_BONE_NAME) : 0u) |
                          (read->selects ? (1u << R2D_SKELETON_BONE_SELECT) : 0u);
    args->shown_out->separating = skeleton_read_inherit_animates(&(SkeletonReadCfg){.state = args->state});
    args->shown_out->separate = skeleton_read_separate_tools(&(SkeletonReadCfg){.state = args->state, .bone = lead});
    args->shown_out->inherit_state =
        read->bound ? R2D_SKELETON_EDITOR_KEY_OFF
                    : skeleton_read_inherit_state(&(SkeletonReadCfg){.state = args->state, .bone = lead});
    args->shown_out->locked = inherited ? (reflects ? 0u : (1u << R2D_SKELETON_BONE_REFLECTION)) : inherits;
    EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg, .number = read->length, .places = BONE_KEYS_PLACES,
               .text_out = args->owns->bone_length);
    args->shown_out->length = args->owns->bone_length;
    args->shown_out->length_locked = !setup;
    args->shown_out->color = args->state->bone_looks[lead].color;
    args->shown_out->icon = args->state->bone_looks[lead].icon;
}

int skeleton_work_split_kept(const SkeletonWorkCfg *args)
{
    unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    if (args->owns->split->open &&
        (!skeleton_read_split_offered(&(SkeletonReadCfg){.state = args->state, .picks_out = picks}) ||
         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = picks, .other = args->owns->split->picks, .bytes = sizeof(picks)) !=
          0)))
    {
        args->owns->split->open = 0;
        args->owns->split->held = 0;
    }
    return args->owns->split->open;
}

const char *skeleton_work_split_text(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_number.put, R2dSkeletonNumberCfg,
               .number = (float)skeleton_read_split_count(&(SkeletonReadCfg){.state = args->state}), .places = 1.0,
               .text_out = args->owns->split_text);
    return args->owns->split_text;
}

void skeleton_work_split_typed(const SkeletonWorkCfg *args)
{
    // an empty field keeps the number
    if (skeleton_work_split_kept(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns}) &&
        (args->length != 0ULL))
    {
        args->owns->split->count =
            EMBED_CALL(r2d_skeleton_split_number.kept, R2dSkeletonSplitCfg, .pane = args->owns->split,
                       .asked = EMBED_CALL(cellul.to_ulong, TransfiguroCfg, .src = args->text));
    }
}

void skeleton_work_split_stepped(const SkeletonWorkCfg *args)
{
    if (skeleton_work_split_kept(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns}))
    {
        args->owns->split->count = EMBED_CALL(r2d_skeleton_split_number.stepped, R2dSkeletonSplitCfg,
                                              .pane = args->owns->split, .up = args->up);
    }
}

void skeleton_work_split_released(const SkeletonWorkCfg *args)
{
    args->owns->split->held = 0;
}

unsigned int skeleton_work_item_begun(const SkeletonWorkCfg *args)
{
    return EMBED_CALL(r2d_skeleton_picked_drag.item_begun, R2dSkeletonPickedDragCfg, .kept = args->owns->bones,
                      .press = args->press, .setup = args->state->editor->mode != R2D_SKELETON_EDITOR_ANIMATE,
                      .vertices_out = args->owns->bones_vertices, .slot = args->slot, .drag_out = args->drag_out);
}

void skeleton_work_bones_begun(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    const int held = skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state});
    EMBED_CALL(r2d_skeleton_picked_drag.begun, R2dSkeletonPickedDragCfg, .kept = args->owns->bones,
               .press = args->press, .bone_picks = held ? args->state->picks->bone_picks : NULL,
               .slot_picks = held ? args->state->picks->slot_picks : NULL,
               .options = skeleton_read_compensating(&(SkeletonReadCfg){.state = args->state}),
               .setup = editor->mode != R2D_SKELETON_EDITOR_ANIMATE, .vertices_out = args->owns->bones_vertices);
}

Reddo2dEditDrag *skeleton_work_bones_kept(const SkeletonWorkCfg *args)
{
    *args->bone_out = (args->at < args->owns->bones->count) ? args->owns->bones->bones[args->at] : REDDO2D_NONE;
    return (args->at < args->owns->bones->count) ? &args->owns->bones->drags[args->at] : NULL;
}

Reddo2dEditDrag *skeleton_work_items_kept(const SkeletonWorkCfg *args)
{
    *args->attachment_out = (args->at < args->owns->bones->items) ? args->owns->bones->item[args->at] : REDDO2D_NONE;
    return (args->at < args->owns->bones->items) ? &args->owns->bones->item_drags[args->at] : NULL;
}

void skeleton_work_bones_put(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_picked_drag.bone_put, R2dSkeletonPickedDragCfg, .set = args->set_out, .at = args->bone,
               .from = args->from_read, .values = args->values, .changed = args->changed_u32);
}

void skeleton_work_items_put(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_picked_drag.item_put, R2dSkeletonPickedDragCfg, .kept = args->owns->bones,
               .set = args->set_out, .at = args->attachment, .from = args->from_read, .values = args->values,
               .changed = args->changed_u32, .pixels = args->state->tools->pixels);
}

void skeleton_work_bones_moved(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_picked_drag.moved, R2dSkeletonPickedDragCfg, .kept = args->owns->bones,
               .set = args->set_out, .move = args->move, .pixels = args->state->tools->pixels);
}

void skeleton_work_chain_begun(const SkeletonWorkCfg *args)
{
    unsigned int bones[REDDO2D_BONES];
    const unsigned int count = EMBED_CALL(
        r2d_skeleton_picked_drag.chain, R2dSkeletonPickedDragCfg, .skeleton_read = args->skeleton, .at = args->bone,
        .bone_picks =
            skeleton_read_picks_held(&(SkeletonReadCfg){.state = args->state}) ? args->state->picks->bone_picks : NULL,
        .bones_out = bones);
    EMBED_CALL(reddo2d_edit.chain_begun, Reddo2dEditCfg, .pose_read = args->pose, .bones = bones, .count = count,
               .chain = args->owns->chain);
}

void skeleton_work_compensate_forced(const SkeletonWorkCfg *args)
{
    args->owns->compensate->forced = REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES;
}

void skeleton_work_compensate_dropped(const SkeletonWorkCfg *args)
{
    if (args->owns->compensate->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->owns->compensate->cell, g_skeleton_owner);
        args->owns->compensate->cell = NULL;
    }
    args->owns->compensate->held = 0;
    args->owns->compensate->applied = 0u;
}

void skeleton_work_compensate_released(const SkeletonWorkCfg *args)
{
    skeleton_work_compensate_dropped(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    args->owns->compensate->forced = 0u;
}

int skeleton_work_compensate_run_put(const SkeletonWorkCfg *args)
{
    R2dSkeletonRun *const run = &args->read_out_out->run;
    if ((run->cell == NULL) || (run->line == 0u))
    {
        return (int)skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = run});
    }
    run->ends[1] = args->owns->compensate->put ? args->owns->compensate->end : run->ends[1];
    // the end of the run counts from its first line, which it takes from column 0
    Position end = {0ULL, 0ULL};
    end.line = EMBED_CALL(r2d_skeleton_run.end, R2dSkeletonRunCfg, .text = run->cell, .length = run->bytes,
                          .units_out = &end.col);
    end.line += run->ends[0].line;
    const int put = skeleton_read_run_put(&(SkeletonReadCfg){.state = args->state, .key = args->key, .run = run}) != 0u;
    args->owns->compensate->end = put ? end : args->owns->compensate->end;
    args->owns->compensate->put = args->owns->compensate->put || put;
    if (put)
    {
        // the cursor goes back to the statement of the bone, and the bone stays the selection
        skeleton_work_cursor_placed(&(SkeletonWorkCfg){.state = args->state, .key = args->key, .line_u64 = run->line});
    }
    return put;
}

const float *skeleton_work_handles(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    unsigned int attached = 0u;
    const int edits = (args->state->shape->path_editing && (editor->mode == R2D_SKELETON_EDITOR_SETUP)) ||
                      (skeleton_read_mesh_editing(&(SkeletonReadCfg){.state = args->state}) != 0u) || args->state->play->playing;
    const int tooled = (args->state->tools->tool > REDDO2D_TOOL_ROTATE) && (args->state->tools->tool <= REDDO2D_TOOL_SHEAR);
    const Reddo2dEditDrag *const kept =
        (tooled && !edits) ? skeleton_read_values_drag(&(SkeletonReadCfg){.state = args->state, .attached = &attached})
                           : NULL;
    // an attachment takes no shear
    if ((kept == NULL) || ((attached != 0u) && (args->state->tools->tool == REDDO2D_TOOL_SHEAR)))
    {
        return NULL;
    }
    Reddo2dEditDrag drag = *kept;
    drag.tool = args->state->tools->tool;
    drag.axes = args->state->tools->axes;
    if ((attached == R2D_SKELETON_HANDLE_VERTICES) && (drag.tool == REDDO2D_TOOL_SCALE))
    {
        // the vertices stretch along the axes of the bone of their `slot`
        drag.world.a = drag.parent.a;
        drag.world.b = drag.parent.b;
        drag.world.c = drag.parent.c;
        drag.world.d = drag.parent.d;
    }
    if (!EMBED_CALL(reddo2d_edit_bone.axed, Reddo2dEditCfg, .drag_read = &drag,
                    .transform_out = &args->owns->handles->shown[2]))
    {
        return NULL;
    }
    // a moved origin of Scale takes its handles with it
    const float *const origin = skeleton_work_origin(&(SkeletonWorkCfg){.state = args->state, .owns = args->owns});
    args->owns->handles->shown[0] = (origin != NULL) ? origin[0] : drag.world.x;
    args->owns->handles->shown[1] = (origin != NULL) ? origin[1] : drag.world.y;
    return args->owns->handles->shown;
}

void skeleton_work_handle_released(const SkeletonWorkCfg *args)
{
    args->owns->handles->held = 0u;
}

void skeleton_work_drag_kept(const SkeletonWorkCfg *args)
{
    EMBED_CALL(r2d_skeleton_take.marked, R2dSkeletonTakeCfg, .take = args->owns->keys_take, .owner = g_skeleton_owner);
    EMBED_CALL(r2d_skeleton_take.kept, R2dSkeletonTakeCfg, .take_read = args->owns->keys_take,
               .kept = args->owns->offset_kept);
}

int skeleton_work_region_grabbed(const SkeletonWorkCfg *args)
{
    const SkeletonEditor *const editor = args->state->editor;
    args->owns->region_drag->held = 0;
    args->owns->region_drag->written = 0;
    if ((editor->mode != R2D_SKELETON_EDITOR_SETUP) || (args->state->tools->tool >= REDDO2D_TOOL_SHEAR))
    {
        return 0;
    }
    args->owns->region_drag->held =
        EMBED_CALL(reddo2d_edit_region.begun, Reddo2dEditCfg, .pose_read = args->pose, .attachment = args->attachment,
                   .tool = args->state->tools->tool, .axes = args->state->tools->axes, .x = args->x, .y = args->y,
                   .drag = &args->owns->region_drag->drag);
    // the lines of a skeleton count from 1
    args->owns->region_drag->line = (unsigned long long)args->skeleton->attachments[args->attachment].line - 1ULL;
    args->owns->region_drag->x = args->x;
    args->owns->region_drag->y = args->y;
    return args->owns->region_drag->held;
}

int skeleton_work_region_dragged(const SkeletonWorkCfg *args)
{
    // a move that stays at the press writes nothing until the drag writes once
    if (!args->owns->region_drag->written && (args->args->x == args->owns->region_drag->x) &&
        (args->args->y == args->owns->region_drag->y))
    {
        return 0;
    }
    Reddo2dPoseValues values;
    const unsigned int changed =
        EMBED_CALL(reddo2d_edit.moved, Reddo2dEditCfg, .drag = &args->owns->region_drag->drag, .x = args->args->x,
                   .y = args->args->y, .grip = args->args->grip, .keep = args->args->keep, .values_out = &values);
    skeleton_read_region_snapped(&(SkeletonReadCfg){.state = args->state, .values_out = &values, .changed = changed});
    const int taken = skeleton_work_line_written(
        &(SkeletonWorkCfg){.state = args->state,
                           .key = args->args->key,
                           .line_u64 = args->owns->region_drag->line,
                           .values = &values,
                           .changed_u32 = changed,
                           .drag = args->owns->region_drag->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN});
    args->owns->region_drag->written = args->owns->region_drag->written || taken;
    return taken;
}

void skeleton_work_region_released(const SkeletonWorkCfg *args)
{
    args->owns->region_drag->held = 0;
    args->owns->region_drag->written = 0;
}

void skeleton_work_transforms_vertices_copied(const SkeletonWorkCfg *args)
{
    SkeletonTransforms *const transforms = args->owns->transforms;
    const unsigned int slot = args->state->shape->shape - 1u;
    if ((slot >= args->skeleton->count.slots) ||
        !EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = args->pose, .slot = slot,
                    .vertices_out = args->owns->transforms_vertices))
    {
        return;
    }
    const unsigned int count = EMBED_CALL(
        r2d_skeleton_transform_copy.places, R2dSkeletonTransformCopyCfg, .order = args->state->transforms_order,
        .vertices = args->owns->transforms_vertices, .bone = &args->pose->bones[args->skeleton->slots[slot].bone],
        .world_out = transforms->world, .local_out = transforms->local);
    // with no place, the last copy stays
    if (count != 0u)
    {
        transforms->vertices = count;
        transforms->holds = TRANSFORMS_VERTICES;
    }
}

void skeleton_work_transforms_dropped(const SkeletonWorkCfg *args)
{
    args->owns->transforms->holds = TRANSFORMS_NONE;
    args->owns->transforms->asks = 0;
}

void skeleton_work_transforms_bones_pasted(const SkeletonWorkCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->press->skeleton;
    const R2dSkeletonTransformCopied *const copied = &args->state->transforms->bones;
    unsigned int own = REDDO2D_NONE;
    int named = 1;
    Reddo2dEditDrag *kept = skeleton_work_bones_kept(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .at = 0u, .bone_out = &own});
    for (unsigned int at = 1u; named && (kept != NULL); at += 1u)
    {
        named = EMBED_CALL(r2d_skeleton_transform_copy.named, R2dSkeletonTransformCopyCfg, .copied = copied,
                           .name = skeleton->bones[own].name);
        kept = skeleton_work_bones_kept(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .at = at, .bone_out = &own});
    }
    kept = skeleton_work_bones_kept(
        &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .at = 0u, .bone_out = &own});
    // the kept bones have the order of the table, and there a parent stands before its children
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        const Reddo2dEditTransform *const copy =
            EMBED_CALL(r2d_skeleton_transform_copy.given, R2dSkeletonTransformCopyCfg, .copied = copied, .at = at - 1u,
                       .name = skeleton->bones[own].name, .by_name = named);
        if (copy != NULL)
        {
            Reddo2dPoseValues values;
            EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = args->pose_out, .bone = own,
                       .tool = args->press->tool, .axes = args->press->axes, .drag = kept);
            const unsigned int changed = EMBED_CALL(reddo2d_edit_transform.pasted, Reddo2dEditCfg, .drag_read = kept,
                                                    .copy_read = copy, .axes = args->axes, .values_out = &values);
            skeleton_work_bones_put(&(SkeletonWorkCfg){.state = args->state,
                                                       .set_out = args->owns->transforms_set,
                                                       .bone = own,
                                                       .from_read = &kept->local,
                                                       .values = &values,
                                                       .changed_u32 = changed});
            args->pose_out->bones[own].local = values;
            EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = args->pose_out);
        }
        kept = skeleton_work_bones_kept(
            &(SkeletonWorkCfg){.state = args->state, .owns = args->owns, .at = at, .bone_out = &own});
    }
}

float skeleton_work_values_shown(const SkeletonWorkCfg *args)
{
    return EMBED_CALL(r2d_skeleton_value_field.shown, R2dSkeletonValueFieldCfg, .at = args->at,
                      .number = args->number_f32, .setup = args->state->editor->mode == R2D_SKELETON_EDITOR_SETUP);
}

void skeleton_work_values_released(const SkeletonWorkCfg *args)
{
    args->owns->values->held = 0u;
}
