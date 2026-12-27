// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_picked_drag.c: the drags of the selected bones and attachments together, and the change that a move gives
// each of them.
//
// Each one takes the change of the one under the pointer along its own axes (edit_bone.c). An attachment has a place, a
// rotation and a scale on the bone of its `slot`, as a bone has on its parent. Setup mode alone changes an attachment,
// and Shear changes none
#include "skeleton_picked_drag.h"

#include "../../../includes/base/arith/arith.h"
#include "skeleton_vertex_number.h"

// the values that an attachment has
#define PICKED_ITEM                                                                                                    \
    (REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y) | REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) |   \
     REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y))

// 1 where the set `bits` has the record `at`, 0 where it is EMBED_NULL
static int picked_held(const unsigned long long *bits, unsigned int at)
{
    return (bits != EMBED_NULL) && (((bits[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL);
}

// 1 where the selection has a bone above the bone `bone` of the press
static int picked_under(const R2dSkeletonPickedDragCfg *args, unsigned int bone)
{
    const Reddo2dSkeleton *const skeleton = args->press->skeleton;
    int under = 0;
    unsigned int at = skeleton->bones[bone].parent;
    // a skeleton has no loop of parents, and the bound ends the walk at the most bones
    for (unsigned int step = 0u; !under && (at != REDDO2D_NONE) && (step < REDDO2D_BONES); step += 1u)
    {
        under = picked_held(args->bone_picks, at);
        at = skeleton->bones[at].parent;
    }
    return under;
}

// 1 where a selected bone carries what stands on the bone `bone` of a `slot`. A bone moves its images with it where
// Images of Compensation is off, and Bones keeps each child bone in its place
static int picked_carries(const R2dSkeletonPickedDragCfg *args, unsigned int bone)
{
    const int keeps = (args->options & REDDO2D_COMPENSATE_BONES) != 0u;
    const int images = (args->options & REDDO2D_COMPENSATE_IMAGES) != 0u;
    return (!keeps && picked_under(args, bone)) || (!images && picked_held(args->bone_picks, bone));
}

unsigned int r2d_skeleton_picked_drag_item_begun(const R2dSkeletonPickedDragCfg *args)
{
    const R2dSkeletonPickedPress *const press = args->press;
    const Reddo2dSkeleton *const skeleton = press->skeleton;
    const unsigned int slot = args->slot;
    Reddo2dEditDrag *const drag = args->drag_out;
    const unsigned int shown = (slot < skeleton->count.slots) ? press->pose->slots[slot].attachment : REDDO2D_NONE;
    // Spine keys no transform of a region
    if ((shown == REDDO2D_NONE) || (!args->setup && (skeleton->attachments[shown].type == REDDO2D_ATTACHMENT_REGION)))
    {
        return REDDO2D_NONE;
    }
    unsigned long long *const word = &args->kept->regions[(shown / 64u) % R2D_SKELETON_ATTACHMENT_WORDS];
    if (EMBED_CALL(reddo2d_edit_region.begun, Reddo2dEditCfg, .pose_read = press->pose, .attachment = shown,
                   .tool = press->tool, .axes = press->axes, .x = press->x, .y = press->y, .drag = drag))
    {
        *word |= 1ULL << (shown % 64u);
        return shown;
    }
    *word &= ~(1ULL << (shown % 64u));
    if (!EMBED_CALL(r2d_skeleton_vertex_number.taken, R2dSkeletonVertexNumberCfg, .pose_read = press->pose,
                    .slot = slot, .vertices_out = args->vertices_out) ||
        !EMBED_CALL(r2d_skeleton_vertex_number.read, R2dSkeletonVertexNumberCfg, .pose_read = press->pose,
                    .vertices_read = args->vertices_out, .setup = args->setup, .drag_out = drag))
    {
        return REDDO2D_NONE;
    }
    drag->tool = press->tool;
    drag->axes = press->axes;
    drag->from_x = press->x;
    drag->from_y = press->y;
    drag->last_x = press->x;
    drag->last_y = press->y;
    // the vertices of a linked mesh are those of its parent, and the change goes there
    const Reddo2dAttachment *const attachment = &skeleton->attachments[shown];
    return (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? attachment->parent : shown;
}

// the attachment of the `slot` `slot` with its drag into `drag`
static unsigned int picked_item(const R2dSkeletonPickedDragCfg *args, unsigned int slot, Reddo2dEditDrag *drag)
{
    R2dSkeletonPickedDragCfg item = *args;
    item.slot = slot;
    item.drag_out = drag;
    return r2d_skeleton_picked_drag_item_begun(&item);
}

// the attachments of the selection kept for the press, in the order of the table
static void picked_items_begun(const R2dSkeletonPickedDragCfg *args, int carries)
{
    const Reddo2dSkeleton *const skeleton = args->press->skeleton;
    R2dSkeletonPickedDrag *const kept = args->kept;
    // the `slot` of each attachment of the selection, from 1
    unsigned int slot_of[REDDO2D_ATTACHMENTS] = {0u};
    Reddo2dEditDrag drag;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        const int takes = picked_held(args->slot_picks, slot) &&
                          !(carries && !args->press->every && picked_carries(args, skeleton->slots[slot].bone));
        const unsigned int at = takes ? picked_item(args, slot, &drag) : REDDO2D_NONE;
        if (at < REDDO2D_ATTACHMENTS)
        {
            slot_of[at] = slot + 1u;
        }
    }
    for (unsigned int at = 0u; (at < skeleton->count.attachments) && (kept->items < REDDO2D_SLOTS); at += 1u)
    {
        if (slot_of[at] != 0u)
        {
            kept->item[kept->items] = picked_item(args, slot_of[at] - 1u, &drag);
            kept->item_drags[kept->items] = drag;
            kept->items += 1u;
        }
    }
}

void r2d_skeleton_picked_drag_begun(const R2dSkeletonPickedDragCfg *args)
{
    const R2dSkeletonPickedPress *const press = args->press;
    const Reddo2dSkeleton *const skeleton = press->skeleton;
    R2dSkeletonPickedDrag *const kept = args->kept;
    kept->count = 0u;
    kept->items = 0u;
    kept->bone = press->bone;
    kept->attachment = press->attachment;
    kept->line = press->line;
    const int several = !press->alone && (args->bone_picks != EMBED_NULL);
    // Bones of Compensation keeps a child bone in its place, and then no selected bone carries another
    const int keeps = (args->options & REDDO2D_COMPENSATE_BONES) != 0u;
    const int carries = (press->tool == REDDO2D_TOOL_TRANSLATE) && (press->axes == REDDO2D_AXES_WORLD);
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const int picked = several && picked_held(args->bone_picks, at);
        const int carried = picked && carries && !press->every && !keeps && picked_under(args, at);
        if (carried || (!picked && (at != press->bone)))
        {
            continue;
        }
        kept->bones[kept->count] = at;
        EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = press->pose, .bone = at, .tool = press->tool,
                   .axes = press->axes, .x = press->x, .y = press->y, .drag = &kept->drags[kept->count]);
        kept->count += 1u;
    }
    if (several && (press->tool < REDDO2D_TOOL_SHEAR))
    {
        picked_items_begun(args, carries);
    }
}

void r2d_skeleton_picked_drag_bone_put(const R2dSkeletonPickedDragCfg *args)
{
    R2dSkeletonBonesSet *const set = args->set;
    if (set->count < REDDO2D_BONES)
    {
        set->bones[set->count] = args->at;
        set->from[set->count] = *args->from;
        set->values[set->count] = *args->values;
        set->changed[set->count] = args->changed;
        set->count += 1u;
    }
}

void r2d_skeleton_picked_drag_snapped(const R2dSkeletonPickedDragCfg *args)
{
    const unsigned int place = REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y);
    if ((args->changed & place) == 0u)
    {
        return;
    }
    // a rounded 0 below 0 adds 0 and loses its sign
    args->values_out->x = (arith_round_f32(args->values_out->x * 2.0f) * 0.5f) + 0.0f;
    args->values_out->y = (arith_round_f32(args->values_out->y * 2.0f) * 0.5f) + 0.0f;
}

void r2d_skeleton_picked_drag_item_put(const R2dSkeletonPickedDragCfg *args)
{
    R2dSkeletonBonesSet *const set = args->set;
    if (set->items < REDDO2D_SLOTS)
    {
        Reddo2dEditItem *const item = &set->item[set->items];
        *item = (Reddo2dEditItem){
            .attachment = args->at, .from = *args->from, .to = *args->values, .changed = args->changed & PICKED_ITEM};
        const unsigned long long word = args->kept->regions[(args->at / 64u) % R2D_SKELETON_ATTACHMENT_WORDS];
        if (args->pixels && (((word >> (args->at % 64u)) & 1ULL) != 0ULL))
        {
            EMBED_CALL(r2d_skeleton_picked_drag_snapped, R2dSkeletonPickedDragCfg, .changed = args->changed,
                       .values_out = &item->to);
        }
        set->items += 1u;
    }
}

// The change that the move gives the one that `drag` keeps, into `values`. The one under the pointer has it, where
// `lead` is 1, and another one follows it. The answer has the bits of the values that change
static unsigned int picked_followed(const R2dSkeletonPickedMove *move, const Reddo2dEditDrag *drag, int lead,
                                    Reddo2dPoseValues *values)
{
    *values = *move->values;
    return lead ? move->changed
                : EMBED_CALL(reddo2d_edit_bone.followed, Reddo2dEditCfg, .drag = move->drag, .drag_read = drag,
                             .grip = move->grip, .keep = move->keep, .values_out = values);
}

void r2d_skeleton_picked_drag_moved(const R2dSkeletonPickedDragCfg *args)
{
    const R2dSkeletonPickedDrag *const kept = args->kept;
    R2dSkeletonPickedDragCfg put = *args;
    args->set->count = 0u;
    args->set->items = 0u;
    args->set->line = kept->line;
    Reddo2dPoseValues values;
    put.values = &values;
    for (unsigned int at = 0u; at < kept->count; at += 1u)
    {
        put.at = kept->bones[at];
        put.from = &kept->drags[at].local;
        put.changed = picked_followed(args->move, &kept->drags[at], put.at == kept->bone, &values);
        r2d_skeleton_picked_drag_bone_put(&put);
    }
    for (unsigned int at = 0u; at < kept->items; at += 1u)
    {
        put.at = kept->item[at];
        put.from = &kept->item_drags[at].local;
        put.changed = picked_followed(args->move, &kept->item_drags[at], put.at == kept->attachment, &values);
        r2d_skeleton_picked_drag_item_put(&put);
    }
}

unsigned int r2d_skeleton_picked_drag_chain(const R2dSkeletonPickedDragCfg *args)
{
    unsigned int above[REDDO2D_BONES];
    unsigned int count = 0u;
    // The walk goes up from the parent of the bone to its root. Each bone takes the next place, and a selected bone
    // keeps it. A skeleton has no loop of parents, and the bound ends the walk at the most bones
    unsigned int at = args->skeleton_read->bones[args->at].parent;
    for (unsigned int step = 0u; (at != REDDO2D_NONE) && (step + 1u < REDDO2D_BONES); step += 1u)
    {
        above[count] = at;
        count += picked_held(args->bone_picks, at) ? 1u : 0u;
        at = args->skeleton_read->bones[at].parent;
    }
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        args->bones_out[place] = above[count - 1u - place];
    }
    args->bones_out[count] = args->at;
    return count + 1u;
}
