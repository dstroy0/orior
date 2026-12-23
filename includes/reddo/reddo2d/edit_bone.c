// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_bone.c: the Create tool and the bone length tool of Spine. Create puts a new bone under its parent, at the place
// of the press. The drag from there points the bone at the pointer and gives it its length. The same drag puts a bone
// that the skeleton has in a new place, as Alt with Create does.
//
// The length tool takes the tip of a bone along the axis x of the bone. Each selected bone takes the same change of its
// length, and with Alt each child bone moves along that axis by the same amount.
//
// The write puts the new values of some bones into their statements as one run of the text
#include "edit_internal.h"

#include "memoria_operor/memoria_operor.h"

// the least determinant and the least length of an axis that a division takes
#define BONE_SMALL 0.0001f
// the names of a new bone: under a parent, and the first bone of a skeleton
#define BONE_STEM "bone"
#define BONE_ROOT "root"

// the line after the last bone under the bone `parent`, the bone itself among them
static unsigned int bone_line(const Reddo2dSkeleton *skeleton, unsigned int parent)
{
    unsigned char under[REDDO2D_BONES] = {0u};
    unsigned int last = 0u;
    // a parent stands before its children in the table
    for (unsigned int at = parent; at < skeleton->count.bones; at += 1u)
    {
        const unsigned int own = skeleton->bones[at].parent;
        under[at] = ((at == parent) || ((own != REDDO2D_NONE) && (under[own] != 0u))) ? 1u : 0u;
        last = ((under[at] != 0u) && (skeleton->bones[at].line > last)) ? skeleton->bones[at].line : last;
    }
    return last + 1u;
}

// The name of the new bone under the bone `parent` into `name`, or that of the first bone of a skeleton. 1, or 0 where
// it is too long or no name is free
static int bone_named(const Reddo2dSkeleton *skeleton, unsigned int parent, char *name)
{
    char stem[REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(stem, sizeof(stem));
    const int first = parent == REDDO2D_NONE;
    mmgr_line_put(&line, first ? BONE_ROOT : skeleton->bones[parent].name);
    mmgr_line_put(&line, first ? "" : "." BONE_STEM);
    return (mmgr_line_ok(&line) != EMBED_FALSE) && edit_name_free(skeleton, stem, 1u, name);
}

int reddo2d_edit_bone_made(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dPose *const pose = args->pose_read;
    const int first = args->bone == REDDO2D_NONE;
    char name[REDDO2D_CHAIN_BYTES];
    if ((skeleton->count.bones >= REDDO2D_BONES) ||
        (first ? (skeleton->count.bones != 0u) : (args->bone >= skeleton->count.bones)) ||
        !bone_named(skeleton, args->bone, name))
    {
        return 0;
    }
    // the place of the press in the axes of the parent. The first bone takes the axes of the pose
    const Reddo2dPoseBone *const parent = first ? NULL : &pose->bones[args->bone];
    const float across = args->x - (first ? pose->x : parent->world_x);
    const float down = args->y - (first ? pose->y : parent->world_y);
    const float whole = first ? 1.0f : ((parent->a * parent->d) - (parent->b * parent->c));
    if (arith_abs_f32(whole) <= BONE_SMALL)
    {
        return 0;
    }
    const float x = first ? across : (((across * parent->d) - (down * parent->b)) / whole);
    const float y = first ? down : (((down * parent->a) - (across * parent->c)) / whole);
    EditWalk walk = {.line = 1u};
    edit_walked(args, &walk, first ? edit_skin_line(skeleton) : bone_line(skeleton, args->bone), 0);
    const int ends = walk.at >= args->length;
    if (ends && (args->length != 0u) && (args->text[args->length - 1u] != '\n'))
    {
        // a statement after an open last line begins a line of its own
        mmgr_line_ch(args->out, '\n');
    }
    mmgr_line_put(args->out, "bone ");
    statement_name_put(args->out, name);
    mmgr_line_put(args->out, " x ");
    statement_value_put(args->out, (double)edit_rounded(x, EDIT_DRAG));
    mmgr_line_put(args->out, " y ");
    statement_value_put(args->out, (double)edit_rounded(y, EDIT_DRAG));
    mmgr_line_ch(args->out, '\n');
    args->places_out[0] = ends ? 0u : walk.line;
    args->places_out[1] = args->places_out[0];
    *args->lines_out = walk.line;
    return mmgr_line_ok(args->out) != EMBED_FALSE;
}

// the bone `at` of `pose` in the world from the values `values`
static void bone_posed(Reddo2dPose *pose, unsigned int at, const Reddo2dPoseValues *values)
{
    pose->bones[at].local = *values;
    pose->bones[at].applied = *values;
    pose_bone_world(pose, at);
}

unsigned int reddo2d_edit_bone_drawn(const Reddo2dEditCfg *args)
{
    Reddo2dPose *const pose = args->poses;
    const Reddo2dPoseBone *const bone = &pose->bones[args->bone];
    Reddo2dPoseValues *const values = args->values_out;
    const float from_x = args->places_read[0];
    const float from_y = args->places_read[1];
    Reddo2dEditDrag drag;
    bone_posed(pose, args->bone, args->values_read);
    EMBED_CALL(reddo2d_edit_begun, Reddo2dEditCfg, .pose_read = pose, .bone = args->bone,
               .tool = REDDO2D_TOOL_TRANSLATE, .axes = REDDO2D_AXES_PARENT, .x = bone->world_x, .y = bone->world_y,
               .drag = &drag);
    const unsigned int place =
        EMBED_CALL(reddo2d_edit_moved, Reddo2dEditCfg, .drag = &drag, .x = from_x, .y = from_y, .values_out = values);
    const float across = args->x - from_x;
    const float down = args->y - from_y;
    const float far = arith_hypot_f32(across, down);
    values->length = 0.0f;
    if (far > args->grip)
    {
        bone_posed(pose, args->bone, values);
        EMBED_CALL(reddo2d_edit_begun, Reddo2dEditCfg, .pose_read = pose, .bone = args->bone,
                   .tool = REDDO2D_TOOL_ROTATE, .axes = REDDO2D_AXES_WORLD, .x = from_x, .y = from_y, .drag = &drag);
        const unsigned int turn = EMBED_CALL(reddo2d_edit_values_put, Reddo2dEditCfg, .pose_read = pose, .drag = &drag,
                                             .tool = REDDO2D_TOOL_ROTATE, .axes = REDDO2D_AXES_WORLD,
                                             .x = arith_atan2_f32(down, across) * POSE_DEGREES, .values_out = values);
        (void)edit_values_rounded(values, values, turn);
        // the scale of the axis x in the world shares the way to the pointer
        bone_posed(pose, args->bone, values);
        const float stretch = arith_hypot_f32(bone->a, bone->c);
        values->length = (stretch > BONE_SMALL) ? edit_rounded(far / stretch, EDIT_DRAG) : 0.0f;
    }
    return place | REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) | REDDO2D_EDIT_BIT(REDDO2D_BONE_LENGTH);
}

// 1 where the bits of `picks` name the bone `bone`
static int bone_picked(const unsigned long long *picks, unsigned int bone)
{
    return (bone < REDDO2D_BONES) && (((picks[bone / 64u] >> (bone % 64u)) & 1ULL) != 0ULL);
}

int reddo2d_edit_bone_stretched(const Reddo2dEditCfg *args)
{
    Reddo2dPose *const pose = args->poses;
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const Reddo2dPoseBone *const bone = &pose->bones[args->bone];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->changed_out, .val = 0,
               .bytes = REDDO2D_BONES * sizeof(unsigned int));
    const float whole = (bone->a * bone->d) - (bone->b * bone->c);
    if (arith_abs_f32(whole) <= BONE_SMALL)
    {
        return 0;
    }
    // the way of the pointer along the axis x of the bone
    const float across = args->x - args->places_read[0];
    const float down = args->y - args->places_read[1];
    const float along = ((across * bone->d) - (down * bone->b)) / whole;
    float grown[REDDO2D_BONES];
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        Reddo2dPoseValues *const local = &pose->bones[at].local;
        const int picked = bone_picked(args->vertex_picks, at);
        // a length is 0 at least
        const float length =
            picked ? edit_rounded(arith_max_f32(local->length + along, 0.0f), EDIT_DRAG) : local->length;
        grown[at] = length - local->length;
        local->length = length;
        args->changed_out[at] = picked ? REDDO2D_EDIT_BIT(REDDO2D_BONE_LENGTH) : 0u;
        const unsigned int parent = skeleton->bones[at].parent;
        // a parent stands before its children in the table, and its change comes first
        const int carried = ((args->keep & REDDO2D_EDIT_ALONE) != 0u) && bone_picked(args->vertex_picks, parent);
        local->x = carried ? edit_rounded(local->x + grown[parent], EDIT_DRAG) : local->x;
        args->changed_out[at] |= carried ? REDDO2D_EDIT_BIT(REDDO2D_BONE_X) : 0u;
    }
    return 1;
}

int reddo2d_edit_bone_written(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->pose_read->skeleton;
    EditWalk walk = {.line = 1u};
    int written = 1;
    int begun = 0;
    // the bones stand in the order of the text
    for (unsigned int at = 0u; written && (at < skeleton->count.bones); at += 1u)
    {
        if (args->changed_read[at] == 0u)
        {
            continue;
        }
        edit_walked(args, &walk, skeleton->bones[at].line, begun);
        args->places_out[0] = begun ? args->places_out[0] : walk.line;
        begun = 1;
        written = edit_walk_statement(args, &walk, &args->pose_read->bones[at].local, args->changed_read[at]);
    }
    args->places_out[1] = (walk.at < args->length) ? walk.line : 0u;
    return written && begun && (mmgr_line_ok(args->out) != EMBED_FALSE);
}
