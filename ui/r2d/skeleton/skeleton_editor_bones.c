// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_bones.c: a change of the selected bones and attachments together, as in Spine. A press of a tool
// keeps each of them as it is then. Each move gives them the change of the one under the pointer, each along its own
// axes (edit_bone.c). In the axes World, Translate leaves out each one that a selected bone carries.
//
// An attachment has a place, a rotation and a scale on the bone of its `slot`, as a bone has on its parent. Setup mode
// alone changes an attachment, and Shear changes none.
//
// Compensation takes the change first where it is on, or where an attachment is in it (skeleton_editor_compensate.c).
// Else setup mode writes the statements of the bones as one run of the text, and animate mode keeps the change of each
// (skeleton_editor_pose.c)
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

// the bytes that a write adds to a statement at most: each value of a bone with its key
#define BONES_ADDS 256u
// the words with a bit for each attachment
#define BONES_ATTACHMENT_WORDS (REDDO2D_ATTACHMENTS / 64u)
// the values that an attachment has
#define BONES_ITEM                                                                                                     \
    (REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y) | REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) |   \
     REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y))

// The press on the selection: the bone and the attachment under the pointer, each REDDO2D_NONE for none, and the line
// of its statement from 1. Then come the bones that take the change, with their places in the table and their drags.
// Last come the attachments in the same way, in the order of the table
typedef struct
{
    unsigned int bone;
    unsigned int attachment;
    unsigned int line;
    unsigned int count;
    unsigned int bones[REDDO2D_BONES];
    Reddo2dEditDrag drags[REDDO2D_BONES];
    unsigned int items;
    unsigned int item[REDDO2D_SLOTS];
    Reddo2dEditDrag item_drags[REDDO2D_SLOTS];
} SkeletonBones;

static SkeletonBones s_bones;
// a bit for each attachment of the last begins that is a region
static unsigned long long s_bones_regions[BONES_ATTACHMENT_WORDS];

// the read of a write: the change, and the run of the text
typedef struct
{
    const SkeletonEditorBones *set;
    SkeletonEditorRun run;
} SkeletonBonesWrite;

// 1 where the selection has a bone above the bone `bone` of `skeleton`
static int bones_under(const Reddo2dSkeleton *skeleton, unsigned int bone)
{
    int under = 0;
    unsigned int at = skeleton->bones[bone].parent;
    // a skeleton has no loop of parents, and the bound ends the walk at the most bones
    for (unsigned int step = 0u; !under && (at != REDDO2D_NONE) && (step < REDDO2D_BONES); step += 1u)
    {
        under = skeleton_editor_bone_picked(at);
        at = skeleton->bones[at].parent;
    }
    return under;
}

unsigned int skeleton_editor_item_begun(const SkeletonEditorPress *press, unsigned int slot, Reddo2dEditDrag *drag)
{
    const Reddo2dSkeleton *const skeleton = press->skeleton;
    const unsigned int shown = (slot < skeleton->count.slots) ? press->pose->slots[slot].attachment : REDDO2D_NONE;
    // Spine keys no transform of a region
    if ((shown == REDDO2D_NONE) || ((g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE) &&
                                    (skeleton->attachments[shown].type == REDDO2D_ATTACHMENT_REGION)))
    {
        return REDDO2D_NONE;
    }
    if (EMBED_CALL(reddo2d_edit_region.begun, Reddo2dEditCfg, .pose_read = press->pose, .attachment = shown,
                   .tool = press->tool, .axes = press->axes, .x = press->x, .y = press->y, .drag = drag))
    {
        s_bones_regions[(shown / 64u) % BONES_ATTACHMENT_WORDS] |= 1ULL << (shown % 64u);
        return shown;
    }
    s_bones_regions[(shown / 64u) % BONES_ATTACHMENT_WORDS] &= ~(1ULL << (shown % 64u));
    if (!skeleton_editor_vertices_numbered(skeleton, press->pose, slot, NULL, drag))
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

// 1 where a selected bone carries what stands on the bone `bone` of a `slot`. A bone moves its images with it where
// Images of Compensation is off, and Bones keeps each child bone in its place
static int bones_carries(const Reddo2dSkeleton *skeleton, unsigned int bone)
{
    const unsigned int options = skeleton_editor_compensating();
    const int keeps = (options & REDDO2D_COMPENSATE_BONES) != 0u;
    const int images = (options & REDDO2D_COMPENSATE_IMAGES) != 0u;
    return (!keeps && bones_under(skeleton, bone)) || (!images && skeleton_editor_bone_picked(bone));
}

// the attachments of the selection kept for the press, in the order of the table
static void bones_items_begun(const SkeletonEditorPress *press, int carries)
{
    const Reddo2dSkeleton *const skeleton = press->skeleton;
    // the `slot` of each attachment of the selection, from 1
    unsigned int slot_of[REDDO2D_ATTACHMENTS] = {0u};
    Reddo2dEditDrag drag;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        const int takes = skeleton_editor_slot_picked(slot) &&
                          !(carries && !press->every && bones_carries(skeleton, skeleton->slots[slot].bone));
        const unsigned int at = takes ? skeleton_editor_item_begun(press, slot, &drag) : REDDO2D_NONE;
        if (at < REDDO2D_ATTACHMENTS)
        {
            slot_of[at] = slot + 1u;
        }
    }
    for (unsigned int at = 0u; (at < skeleton->count.attachments) && (s_bones.items < REDDO2D_SLOTS); at += 1u)
    {
        if (slot_of[at] != 0u)
        {
            s_bones.item[s_bones.items] = skeleton_editor_item_begun(press, slot_of[at] - 1u, &drag);
            s_bones.item_drags[s_bones.items] = drag;
            s_bones.items += 1u;
        }
    }
}

void skeleton_editor_bones_begun(const SkeletonEditorPress *press)
{
    const Reddo2dSkeleton *const skeleton = press->skeleton;
    s_bones.count = 0u;
    s_bones.items = 0u;
    s_bones.bone = press->bone;
    s_bones.attachment = press->attachment;
    s_bones.line = press->line;
    const int several = !press->alone && skeleton_editor_picks_held();
    // Bones of Compensation keeps a child bone in its place, and then no selected bone carries another
    const int keeps = (skeleton_editor_compensating() & REDDO2D_COMPENSATE_BONES) != 0u;
    const int carries = (press->tool == REDDO2D_TOOL_TRANSLATE) && (press->axes == REDDO2D_AXES_WORLD);
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const int picked = several && skeleton_editor_bone_picked(at);
        const int carried = picked && carries && !press->every && !keeps && bones_under(skeleton, at);
        if (carried || (!picked && (at != press->bone)))
        {
            continue;
        }
        s_bones.bones[s_bones.count] = at;
        EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = press->pose, .bone = at, .tool = press->tool,
                   .axes = press->axes, .x = press->x, .y = press->y, .drag = &s_bones.drags[s_bones.count]);
        s_bones.count += 1u;
    }
    if (several && (press->tool < REDDO2D_TOOL_SHEAR))
    {
        bones_items_begun(press, carries);
    }
}

Reddo2dEditDrag *skeleton_editor_bones_kept(unsigned int at, unsigned int *bone)
{
    *bone = (at < s_bones.count) ? s_bones.bones[at] : REDDO2D_NONE;
    return (at < s_bones.count) ? &s_bones.drags[at] : NULL;
}

Reddo2dEditDrag *skeleton_editor_items_kept(unsigned int at, unsigned int *attachment)
{
    *attachment = (at < s_bones.items) ? s_bones.item[at] : REDDO2D_NONE;
    return (at < s_bones.items) ? &s_bones.item_drags[at] : NULL;
}

unsigned int skeleton_editor_bones_line(void)
{
    return s_bones.line;
}

void skeleton_editor_bones_put(SkeletonEditorBones *set, unsigned int bone, const Reddo2dPoseValues *from,
                               const Reddo2dPoseValues *values, unsigned int changed)
{
    if (set->count < REDDO2D_BONES)
    {
        set->bones[set->count] = bone;
        set->from[set->count] = *from;
        set->values[set->count] = *values;
        set->changed[set->count] = changed;
        set->count += 1u;
    }
}

void skeleton_editor_items_put(SkeletonEditorBones *set, unsigned int attachment, const Reddo2dPoseValues *from,
                               const Reddo2dPoseValues *values, unsigned int changed)
{
    if (set->items < REDDO2D_SLOTS)
    {
        set->item[set->items] =
            (Reddo2dEditItem){.attachment = attachment, .from = *from, .to = *values, .changed = changed & BONES_ITEM};
        const unsigned long long word = s_bones_regions[(attachment / 64u) % BONES_ATTACHMENT_WORDS];
        if (((word >> (attachment % 64u)) & 1ULL) != 0ULL)
        {
            skeleton_editor_region_snapped(&set->item[set->items].to, changed);
        }
        set->items += 1u;
    }
}

void skeleton_editor_bones_moved(SkeletonEditorBones *set, const SkeletonEditorMove *move)
{
    set->count = 0u;
    set->items = 0u;
    set->line = s_bones.line;
    for (unsigned int at = 0u; at < s_bones.count; at += 1u)
    {
        const int lead = s_bones.bones[at] == s_bones.bone;
        Reddo2dPoseValues values = *move->values;
        const unsigned int changed = lead ? move->changed
                                          : EMBED_CALL(reddo2d_edit_bone.followed, Reddo2dEditCfg, .drag = move->drag,
                                                       .drag_read = &s_bones.drags[at], .grip = move->grip,
                                                       .keep = move->keep, .values_out = &values);
        skeleton_editor_bones_put(set, s_bones.bones[at], &s_bones.drags[at].local, &values, changed);
    }
    for (unsigned int at = 0u; at < s_bones.items; at += 1u)
    {
        const int lead = s_bones.item[at] == s_bones.attachment;
        Reddo2dPoseValues values = *move->values;
        const unsigned int changed = lead ? move->changed
                                          : EMBED_CALL(reddo2d_edit_bone.followed, Reddo2dEditCfg, .drag = move->drag,
                                                       .drag_read = &s_bones.item_drags[at], .grip = move->grip,
                                                       .keep = move->keep, .values_out = &values);
        skeleton_editor_items_put(set, s_bones.item[at], &s_bones.item_drags[at].local, &values, changed);
    }
}

// the statements of the bones of the write in `skeleton` as one run
static void bones_run_made(const Reddo2dSkeleton *skeleton, void *context)
{
    SkeletonBonesWrite *const write = (SkeletonBonesWrite *)context;
    const SkeletonEditorBones *const set = write->set;
    Reddo2dPose *const pose = g_platform_guard->temporary_buf_alloc(sizeof(Reddo2dPose), g_skeleton_owner);
    const size_t room = (size_t)write->run.length + ((size_t)set->count * BONES_ADDS);
    write->run.cell = (pose != NULL) ? g_platform_guard->temporary_buf_alloc(room, g_skeleton_owner) : NULL;
    if (write->run.cell != NULL)
    {
        unsigned int changed[REDDO2D_BONES] = {0u};
        pose->skeleton = skeleton;
        for (unsigned int at = 0u; at < set->count; at += 1u)
        {
            if (set->bones[at] < skeleton->count.bones)
            {
                pose->bones[set->bones[at]].local = set->values[at];
                changed[set->bones[at]] = set->changed[at];
            }
        }
        VerbaLinea out = mmgr_line_over(write->run.cell, room);
        unsigned int places[2] = {0u, 0u};
        const int made = EMBED_CALL(reddo2d_edit_bone.written, Reddo2dEditCfg, .text = write->run.text,
                                    // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                    .length = (unsigned int)write->run.length, .pose_read = pose,
                                    .changed_read = changed, .out = &out, .places_out = places);
        skeleton_editor_run_made(&write->run, places, out.at, made ? set->line : 0u);
    }
    if (pose != NULL)
    {
        g_platform_guard->buf_release(pose, g_skeleton_owner);
    }
}

static void bones_text_read(const EachTextLengthCfg *args)
{
    SkeletonBonesWrite *const write = (SkeletonBonesWrite *)args->context;
    write->run.text = args->text;
    write->run.length = args->length;
    (void)skeleton_editor_read(
        &(SkeletonEditorRead){.text = args->text, .length = args->length, .use = bones_run_made, .context = write});
}

int skeleton_editor_bones_changed(const char *key, const SkeletonEditorBones *set, unsigned int drag)
{
    int taken = 0;
    return skeleton_editor_compensate_moved(key, set, drag, &taken) ? taken
                                                                    : skeleton_editor_bones_written(key, set, drag);
}

int skeleton_editor_bones_written(const char *key, const SkeletonEditorBones *set, unsigned int drag)
{
    if (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_ANIMATE)
    {
        return skeleton_editor_chain_keyed(set->bones, set->count, set->values, set->changed, drag);
    }
    SkeletonBonesWrite write = {.set = set};
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = key, .each = bones_text_read, .context = &write);
    write.run.drag = drag;
    const unsigned int line = skeleton_editor_run_put(key, &write.run);
    if (line != 0u)
    {
        skeleton_editor_cursor_placed(key, line);
    }
    return line != 0u;
}
