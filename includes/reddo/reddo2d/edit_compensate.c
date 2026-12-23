// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_compensate.c: Compensation of Spine. A bone moves, turns or stretches, and what it carries stays in its place in
// the world. With Bones, each child bone takes the opposite transform. With Images, each attachment of the bone does: a
// region in its statement, and an attachment with vertices in its block.
//
// Two poses of one skeleton give the opposite transform, one with the old values of the bone and one with the new. The
// place of a thing in the world comes from the first, and its values come back through the second. No constraint acts
// in the two poses. A matrix of a region has no shear, and thus a scale of only one axis can move the image of a turned
// region.
#include "edit_internal.h"

#include "memoria_operor/memoria_operor.h"

// the least determinant of a bone that gives its things back
#define COMPENSATE_SMALL 0.0001f
// the values that the statement of a region has, without the shear
#define COMPENSATE_REGION                                                                                              \
    (REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y) | REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) |   \
     REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y))
#define COMPENSATE_BONE (COMPENSATE_REGION | REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y))

// The walk of the text of a write: the byte that begins the next line, and the number of that line from 1
typedef struct
{
    unsigned int at;
    unsigned int line;
} CompensateWalk;

// the matrix of the posed bone `bone` with its place
static PoseMatrix compensate_matrix(const Reddo2dPoseBone *bone)
{
    return (PoseMatrix){.a = bone->a, .b = bone->b, .c = bone->c, .d = bone->d, .x = bone->world_x, .y = bone->world_y};
}

// 1 where the matrix of `bone` has an inverse
static int compensate_whole(const Reddo2dPoseBone *bone)
{
    return arith_abs_f32((bone->a * bone->d) - (bone->b * bone->c)) > COMPENSATE_SMALL;
}

// each bone of `pose` in the world from its own values, with no constraint
static void compensate_placed(Reddo2dPose *pose)
{
    // a parent stands before its children in the table
    for (unsigned int at = 0u; at < pose->skeleton->count.bones; at += 1u)
    {
        pose->bones[at].applied = pose->bones[at].local;
        pose_bone_world(pose, at);
    }
}

// The values `local` of a thing whose matrix in the world is `world`, moved from the parent `from` to the parent `to`
// with the same matrix. They go into `values`, rounded. The answer has the bits of `keys` that change
static unsigned int compensate_carried(PoseMatrix from, PoseMatrix to, PoseMatrix world, const Reddo2dPoseValues *local,
                                       unsigned int keys, Reddo2dPoseValues *values)
{
    Reddo2dPoseValues before = *local;
    Reddo2dPoseValues after = *local;
    pose_values_found(from, world, 0, &before);
    pose_values_found(to, world, 0, &after);
    *values = *local;
    edit_values_carried(&before, &after, values);
    values->x = after.x;
    values->y = after.y;
    return edit_values_rounded(values, local, keys);
}

unsigned int reddo2d_edit_compensation_posed(const Reddo2dEditCfg *args)
{
    Reddo2dPose *const from = &args->poses[0];
    Reddo2dPose *const to = &args->poses[1];
    const Reddo2dSkeleton *const skeleton = from->skeleton;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = from, .bytes = sizeof(Reddo2dPose));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->changed_out, .val = 0,
               .bytes = REDDO2D_BONES * sizeof(unsigned int));
    to->bones[args->bone].local = *args->values_read;
    compensate_placed(from);
    compensate_placed(to);
    if (!compensate_whole(&from->bones[args->bone]) || !compensate_whole(&to->bones[args->bone]))
    {
        return 0u;
    }
    const unsigned int carried = ((args->options & REDDO2D_COMPENSATE_BONES) != 0u) ? skeleton->count.bones : 0u;
    for (unsigned int at = 0u; at < carried; at += 1u)
    {
        if (skeleton->bones[at].parent == args->bone)
        {
            const PoseMatrix world = compensate_matrix(&from->bones[at]);
            args->changed_out[at] = compensate_carried(pose_parent(from, at), pose_parent(to, at), world,
                                                       &from->bones[at].local, COMPENSATE_BONE, &to->bones[at].local);
        }
    }
    // the vertices with weights take the places of the bones after their compensation
    compensate_placed(to);
    return args->options;
}

// the text of `args` from the walk to the line `line`, onto `out` where `copies` is 1
static void compensate_walked(const Reddo2dEditCfg *args, CompensateWalk *walk, unsigned int line, int copies)
{
    const unsigned int from = walk->at;
    while ((walk->line < line) && (walk->at < args->length))
    {
        const StatementLine next = statement_line(args->text, args->length, walk->at);
        walk->at = edit_text_next(args, &next);
        walk->line += 1u;
    }
    if (copies)
    {
        (void)mmgr_line_put_n(args->out, args->text + from, (size_t)walk->at - from);
    }
}

// the line end that the walk passed last onto `out`, where the text has one there
static void compensate_ended(const Reddo2dEditCfg *args, const CompensateWalk *walk)
{
    if ((walk->at != 0u) && (args->text[walk->at - 1u] == '\n'))
    {
        mmgr_line_ch(args->out, '\n');
    }
}

// The statement at the walk onto `out`, with the values of `values` that the bits of `changed` name. 1, or 0 for a
// statement of another thing
static int compensate_statement(const Reddo2dEditCfg *args, CompensateWalk *walk, const Reddo2dPoseValues *values,
                                unsigned int changed)
{
    const unsigned int from = walk->at;
    compensate_walked(args, walk, walk->line + 1u, 0);
    const int ended = (walk->at > from) && (args->text[walk->at - 1u] == '\n');
    const int written = EMBED_CALL(reddo2d_edit_written, Reddo2dEditCfg, .text = args->text + from,
                                   .length = walk->at - from - (ended ? 1u : 0u), .values_read = values,
                                   .changed = changed, .out = args->out);
    compensate_ended(args, walk);
    return written;
}

// The place `place` on the posed bone `from`, x and y, changed into the place on `to` that stands at the same place in
// the world. A bone with no inverse leaves it
static void compensate_place(const Reddo2dPoseBone *from, const Reddo2dPoseBone *to, float *place)
{
    if (!compensate_whole(to))
    {
        return;
    }
    const float across = (from->a * place[0]) + (from->b * place[1]) + from->world_x - to->world_x;
    const float down = (from->c * place[0]) + (from->d * place[1]) + from->world_y - to->world_y;
    const float inverse = 1.0f / ((to->a * to->d) - (to->b * to->c));
    place[0] = ((across * to->d) - (down * to->b)) * inverse;
    place[1] = ((down * to->a) - (across * to->c)) * inverse;
}

// The vertices of the attachment `at` into `vertices_out`, with the place of each on its bones carried from the first
// pose to the second. With `carries` at 0, they keep their numbers. 1, or 0 for an attachment with none of its own
static int compensate_vertices(const Reddo2dEditCfg *args, unsigned int at, int carries)
{
    Reddo2dPose *const from = &args->poses[0];
    const Reddo2dPose *const to = &args->poses[1];
    const Reddo2dAttachment *const attachment = &from->skeleton->attachments[at];
    if (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH)
    {
        return 0;
    }
    // the take reads the attachment that the `slot` shows, and the pose is a copy for this write
    const unsigned int shown = from->slots[attachment->slot].attachment;
    Reddo2dEditVertices *const set = args->vertices_out;
    from->slots[attachment->slot].attachment = at;
    const int taken = EMBED_CALL(reddo2d_edit_vertices_taken, Reddo2dEditCfg, .pose_read = from,
                                 .slot = attachment->slot, .vertices_out = set);
    from->slots[attachment->slot].attachment = shown;
    unsigned int number = 0u;
    unsigned int weight = 0u;
    for (unsigned int vertex = 0u; taken && carries && (vertex < set->vertices); vertex += 1u)
    {
        const unsigned int size = edit_vertex_size(set, number);
        const int weighted = set->weighted != 0u;
        // a vertex has its x and y, or the count of its bones, and then x, y and the weight for each bone
        const unsigned int bones = weighted ? ((size - 1u) / 3u) : 1u;
        for (unsigned int each = 0u; each < bones; each += 1u)
        {
            const unsigned int bone = weighted ? set->bone[weight + each] : args->bone;
            compensate_place(&from->bones[bone], &to->bones[bone],
                             &set->number[number + (weighted ? (1u + (3u * each)) : 0u)]);
        }
        number += size;
        weight += weighted ? bones : 0u;
    }
    return taken;
}

// The first bone from `at` on that the write takes: the bone, or a child bone with Bones on, also one that stays the
// same. Thus each move of a drag writes the same statements. The count of the bones for none
static unsigned int compensate_bone_next(const Reddo2dEditCfg *args, unsigned int at)
{
    const Reddo2dSkeleton *const skeleton = args->poses[0].skeleton;
    const unsigned int count = skeleton->count.bones;
    const int children = (args->options & REDDO2D_COMPENSATE_BONES) != 0u;
    unsigned int next = at;
    while ((next < count) && (next != args->bone) && !(children && (skeleton->bones[next].parent == args->bone)))
    {
        next += 1u;
    }
    return next;
}

// the first attachment from `at` on that the bone of the write carries, or the count of the attachments
static unsigned int compensate_attachment_next(const Reddo2dEditCfg *args, unsigned int at)
{
    const Reddo2dSkeleton *const skeleton = args->poses[0].skeleton;
    const unsigned int count = skeleton->count.attachments;
    unsigned int next = ((args->options & REDDO2D_COMPENSATE_IMAGES) != 0u) ? at : count;
    while ((next < count) && (skeleton->slots[skeleton->attachments[next].slot].bone != args->bone))
    {
        next += 1u;
    }
    return next;
}

// The attachment `at` onto `out` from its statement at the walk on. An attachment that stays the same keeps its text
static int compensate_attachment(const Reddo2dEditCfg *args, CompensateWalk *walk, unsigned int at)
{
    const Reddo2dPose *const from = &args->poses[0];
    const Reddo2dPose *const to = &args->poses[1];
    const int carries = compensate_whole(&from->bones[args->bone]) && compensate_whole(&to->bones[args->bone]);
    Reddo2dEditDrag drag;
    if (EMBED_CALL(reddo2d_edit_region_begun, Reddo2dEditCfg, .pose_read = from, .attachment = at, .drag = &drag))
    {
        const PoseMatrix world = {.a = drag.world.a,
                                  .b = drag.world.b,
                                  .c = drag.world.c,
                                  .d = drag.world.d,
                                  .x = drag.world.x,
                                  .y = drag.world.y};
        Reddo2dPoseValues values = drag.local;
        const unsigned int changed = carries ? compensate_carried(compensate_matrix(&from->bones[args->bone]),
                                                                  compensate_matrix(&to->bones[args->bone]), world,
                                                                  &drag.local, COMPENSATE_REGION, &values)
                                             : 0u;
        return compensate_statement(args, walk, &values, changed);
    }
    if (!compensate_vertices(args, at, carries))
    {
        compensate_walked(args, walk, walk->line + 1u, 1);
        return 1;
    }
    unsigned int lines = 0u;
    const int written = EMBED_CALL(reddo2d_edit_vertices_written, Reddo2dEditCfg, .text = args->text,
                                   .length = args->length, .line = walk->line, .skeleton_read = from->skeleton,
                                   .vertices_read = args->vertices_out, .out = args->out, .lines_out = &lines);
    compensate_walked(args, walk, walk->line + lines, 0);
    compensate_ended(args, walk);
    return written;
}

int reddo2d_edit_compensation_written(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->poses[0].skeleton;
    CompensateWalk walk = {.line = 1u};
    unsigned int bone = compensate_bone_next(args, 0u);
    unsigned int attachment = compensate_attachment_next(args, 0u);
    int written = 1;
    int begun = 0;
    // the bones stand in the order of the text, and so do the attachments, and one walk takes both in that order
    while (written && ((bone < skeleton->count.bones) || (attachment < skeleton->count.attachments)))
    {
        const unsigned int bone_line = (bone < skeleton->count.bones) ? skeleton->bones[bone].line : REDDO2D_NONE;
        const unsigned int attachment_line =
            (attachment < skeleton->count.attachments) ? skeleton->attachments[attachment].line : REDDO2D_NONE;
        const int bones = bone_line < attachment_line;
        const unsigned int line = bones ? bone_line : attachment_line;
        compensate_walked(args, &walk, line, begun);
        args->places_out[0] = begun ? args->places_out[0] : line;
        begun = 1;
        if (bones)
        {
            const unsigned int changed = (bone == args->bone) ? args->changed : args->changed_read[bone];
            written = compensate_statement(args, &walk, &args->poses[1].bones[bone].local, changed);
            bone = compensate_bone_next(args, bone + 1u);
        }
        else
        {
            written = compensate_attachment(args, &walk, attachment);
            attachment = compensate_attachment_next(args, attachment + 1u);
        }
    }
    args->places_out[1] = (walk.at < args->length) ? walk.line : 0u;
    return written && begun && mmgr_line_ok(args->out);
}
