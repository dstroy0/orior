// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_bones.c: a change of the selected bones together, as in Spine. A press of a tool keeps each selected
// bone as it is then. Each move gives them the change of the bone under the pointer, each along its own axes
// (edit_bone.c). In the axes World, Translate leaves out a bone under another selected bone, which carries it.
//
// Compensation takes a change of the bones first where it is on (skeleton_editor_compensate.c). Else setup mode writes
// their statements as one run of the text, and animate mode keeps the change of each (skeleton_editor_pose.c)
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/document.h"
#include "../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

// the bytes that a write adds to a statement at most: each value of a bone with its key
#define BONES_ADDS 256u

// The press on the selected bones without the bone under the pointer: their count, their places in the table, and the
// drag of each. The drag of the bone under the pointer stands with its press (skeleton_editor_drag.c)
typedef struct
{
    unsigned int count;
    unsigned int bones[REDDO2D_BONES];
    Reddo2dEditDrag drags[REDDO2D_BONES];
    // 1 where another selected bone carries the bone under the pointer
    int carried;
} SkeletonBones;

static SkeletonBones s_bones;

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

void skeleton_editor_bones_begun(const Reddo2dSkeleton *skeleton, const Reddo2dPose *pose, unsigned int bone,
                                 const Reddo2dEditDrag *drag)
{
    s_bones.count = 0u;
    s_bones.carried = 0;
    if ((drag == NULL) || !skeleton_editor_bone_picked(bone))
    {
        return;
    }
    // Bones of Compensation keeps a child bone in its place, and then no selected bone carries another
    const int keeps = (skeleton_editor_compensating() & REDDO2D_COMPENSATE_BONES) != 0u;
    const int carries = !keeps && (drag->tool == REDDO2D_TOOL_TRANSLATE) && (drag->axes == REDDO2D_AXES_WORLD);
    s_bones.carried = carries && bones_under(skeleton, bone);
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        if ((at == bone) || !skeleton_editor_bone_picked(at) || (carries && bones_under(skeleton, at)))
        {
            continue;
        }
        s_bones.bones[s_bones.count] = at;
        EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = at, .tool = drag->tool,
                   .axes = drag->axes, .x = drag->from_x, .y = drag->from_y, .drag = &s_bones.drags[s_bones.count]);
        s_bones.count += 1u;
    }
}

void skeleton_editor_bones_one(SkeletonEditorBones *set, unsigned int bone, const Reddo2dPoseValues *from,
                               const Reddo2dPoseValues *values, unsigned int changed)
{
    set->count = 1u;
    set->lit = bone;
    set->bones[0] = bone;
    set->from[0] = *from;
    set->values[0] = *values;
    set->changed[0] = changed;
}

Reddo2dEditDrag *skeleton_editor_bones_kept(unsigned int at, unsigned int *bone)
{
    *bone = (at < s_bones.count) ? s_bones.bones[at] : REDDO2D_NONE;
    return (at < s_bones.count) ? &s_bones.drags[at] : NULL;
}

int skeleton_editor_bones_carried(void)
{
    return s_bones.carried;
}

void skeleton_editor_bones_moved(SkeletonEditorBones *set, Reddo2dEditDrag *drag, float grip, unsigned int keep)
{
    // a bone that another selected bone carries moves with it, and takes no change of its own
    set->count = s_bones.carried ? 0u : set->count;
    for (unsigned int at = 0u; at < s_bones.count; at += 1u)
    {
        const unsigned int place = set->count;
        set->bones[place] = s_bones.bones[at];
        set->from[place] = s_bones.drags[at].local;
        set->changed[place] =
            EMBED_CALL(reddo2d_edit_bone.followed, Reddo2dEditCfg, .drag = drag, .drag_read = &s_bones.drags[at],
                       .grip = grip, .keep = keep, .values_out = &set->values[place]);
        set->count += 1u;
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
        const int made = (set->lit < skeleton->count.bones) &&
                         EMBED_CALL(reddo2d_edit_bone.written, Reddo2dEditCfg, .text = write->run.text,
                                    // a text under REDDO2D_FILE_BYTES fits an unsigned int
                                    .length = (unsigned int)write->run.length, .pose_read = pose,
                                    .changed_read = changed, .out = &out, .places_out = places);
        skeleton_editor_run_made(&write->run, places, out.at, made ? skeleton->bones[set->lit].line : 0u);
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
