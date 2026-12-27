// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_compensate.c: Compensation of Spine. A bone moves, turns or stretches, and what it carries stays in its place in
// the world. With Bones, each child bone takes the opposite transform. With Images, each attachment of the bone does: a
// region in its statement, and an attachment with vertices in its block.
// The write takes changes of attachments too, as a tool on several selected things makes them. An attachment takes its
// own change first, and then the opposite transform of its bone.
//
// In animate mode the vertices alone come back, and they make a deform.
//
// Two poses of one skeleton give the opposite transform, one with the old values of the bone and one with the new. The
// place of a thing in the world comes from the first, and its values come back through the second. No constraint acts
// in the two poses. A matrix of a region has no shear, and thus a scale of only one axis can move the image of a turned
// region.
#include "edit_internal.h"
#include "edit_mesh.h"

#include "memoria_operor/memoria_operor.h"

// the least determinant of a bone that gives its things back
#define COMPENSATE_SMALL 0.0001f
// the bytes that the rotation and the scale add to the statement of a mesh at most
#define COMPENSATE_ADDS 256u
// the values that the statement of a region has, without the shear
#define COMPENSATE_REGION                                                                                              \
    (REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y) | REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) |   \
     REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y))
#define COMPENSATE_BONE (COMPENSATE_REGION | REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y))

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

void edit_bones_placed(Reddo2dPose *pose)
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

// the matrix that the bone `at` has with the values `local` under its parent in `pose`, which stays as it is
static PoseMatrix compensate_target(Reddo2dPose *pose, unsigned int at, const Reddo2dPoseValues *local)
{
    const Reddo2dPoseBone kept = pose->bones[at];
    pose->bones[at].applied = *local;
    pose_bone_world(pose, at);
    const PoseMatrix world = compensate_matrix(&pose->bones[at]);
    pose->bones[at] = kept;
    return world;
}

unsigned int edit_bone_carried(Reddo2dPose *pose, unsigned int bone, unsigned int parent, Reddo2dPoseValues *values)
{
    const Reddo2dPoseValues local = pose->bones[bone].local;
    const unsigned int own = pose->skeleton->bones[bone].parent;
    *values = local;
    edit_bones_placed(pose);
    if ((own == REDDO2D_NONE) || !compensate_whole(&pose->bones[own]) || !compensate_whole(&pose->bones[parent]))
    {
        return 0u;
    }
    return compensate_carried(compensate_matrix(&pose->bones[own]), compensate_matrix(&pose->bones[parent]),
                              compensate_matrix(&pose->bones[bone]), &local, COMPENSATE_BONE, values);
}

unsigned int reddo2d_edit_compensation_posed(const Reddo2dEditCfg *args)
{
    Reddo2dPose *const from = &args->poses[0];
    Reddo2dPose *const to = &args->poses[1];
    const Reddo2dSkeleton *const skeleton = from->skeleton;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = from, .bytes = EMBED_SIZEOF(Reddo2dPose));
    edit_bones_placed(from);
    const int carries = (args->options & REDDO2D_COMPENSATE_BONES) != 0u;
    int acts = 0;
    // a parent stands before its children in the table, and thus each bone finds the new matrix of its parent
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        const unsigned int parent = skeleton->bones[at].parent;
        const int picked = edit_bone_picked(args->vertex_picks, at);
        const Reddo2dPoseValues local = picked ? args->values_read[at] : from->bones[at].local;
        to->bones[at].local = local;
        if (carries && edit_bone_picked(args->vertex_picks, parent) && compensate_whole(&from->bones[parent]) &&
            compensate_whole(&to->bones[parent]))
        {
            const PoseMatrix world = compensate_target(from, at, &local);
            args->changed_out[at] |= compensate_carried(pose_parent(from, at), pose_parent(to, at), world, &local,
                                                        COMPENSATE_BONE, &to->bones[at].local);
        }
        to->bones[at].applied = to->bones[at].local;
        pose_bone_world(to, at);
        acts = acts || (picked && compensate_whole(&from->bones[at]) && compensate_whole(&to->bones[at]));
    }
    return acts ? args->options : 0u;
}

void edit_walked(const Reddo2dEditCfg *args, EditWalk *walk, unsigned int line, int copies)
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
        (void)mmgr_line_put_n(args->out, args->text + from, (embed_word)walk->at - from);
    }
}

// the line end that the walk passed last onto `out`, where the text has one there
static void compensate_ended(const Reddo2dEditCfg *args, const EditWalk *walk)
{
    if ((walk->at != 0u) && (args->text[walk->at - 1u] == '\n'))
    {
        mmgr_line_ch(args->out, '\n');
    }
}

int edit_walk_statement(const Reddo2dEditCfg *args, EditWalk *walk, const Reddo2dPoseValues *values,
                        unsigned int changed)
{
    const unsigned int from = walk->at;
    edit_walked(args, walk, walk->line + 1u, 0);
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

// the change of the attachment `at` in the write, or EMBED_NULL where the write only carries it
static const Reddo2dEditItem *compensate_item(const Reddo2dEditCfg *args, unsigned int at)
{
    const Reddo2dEditItem *found = EMBED_NULL;
    for (unsigned int each = 0u; (found == EMBED_NULL) && (each < args->count); each += 1u)
    {
        found = (args->items_read[each].attachment == at) ? &args->items_read[each] : EMBED_NULL;
    }
    return found;
}

// the bone that the `slot` `slot` has in the first pose
static unsigned int compensate_rode(const Reddo2dEditCfg *args, unsigned int slot)
{
    return (args->bones != EMBED_NULL) ? args->bones[slot] : args->poses[0].skeleton->slots[slot].bone;
}

// The vertices of `vertices_out` moved from the transform `from` of `item` to its transform `to`, on the bone `bone` of
// the first pose. A transform with no inverse moves none
static void compensate_vertices_changed(const Reddo2dEditCfg *args, const Reddo2dEditItem *item, unsigned int bone)
{
    const Reddo2dPose *const pose = &args->poses[0];
    Reddo2dEditVertices *const set = args->vertices_out;
    Reddo2dEditDrag from;
    Reddo2dEditDrag to;
    EMBED_CALL(reddo2d_edit_region_placed, Reddo2dEditCfg, .pose_read = pose, .bone = bone, .values_read = &item->from,
               .drag = &from);
    EMBED_CALL(reddo2d_edit_region_placed, Reddo2dEditCfg, .pose_read = pose, .bone = bone, .values_read = &item->to,
               .drag = &to);
    const Reddo2dEditMatrix *const old = &from.world;
    const float whole = (old->a * old->d) - (old->b * old->c);
    if (arith_abs_f32(whole) <= COMPENSATE_SMALL)
    {
        return;
    }
    const float inverse = 1.0f / whole;
    float places[2u * REDDO2D_EDIT_VERTICES];
    for (unsigned int vertex = 0u; vertex < set->vertices; vertex += 1u)
    {
        const float across = set->world[2u * vertex] - old->x;
        const float down = set->world[(2u * vertex) + 1u] - old->y;
        const float x = ((across * old->d) - (down * old->b)) * inverse;
        const float y = ((down * old->a) - (across * old->c)) * inverse;
        places[2u * vertex] = to.world.x + (to.world.a * x) + (to.world.b * y);
        places[(2u * vertex) + 1u] = to.world.y + (to.world.c * x) + (to.world.d * y);
    }
    edit_vertices_put_at(set, pose, places);
}

// The vertices of the attachment `at` into `vertices_out`, with the place of each on its bones carried from the first
// pose to the second. With `carries` at 0, they keep their numbers. A linked mesh gives the vertices of its parent,
// with the change of the parent. 1, or 0 for an attachment with none
static int compensate_vertices(const Reddo2dEditCfg *args, unsigned int at, int carries)
{
    Reddo2dPose *const from = &args->poses[0];
    const Reddo2dPose *const to = &args->poses[1];
    const Reddo2dAttachment *const attachment = &from->skeleton->attachments[at];
    // the take reads the attachment that the `slot` shows, and the pose is a copy for this write
    const unsigned int shown = from->slots[attachment->slot].attachment;
    const unsigned int own = from->skeleton->slots[attachment->slot].bone;
    const unsigned int rode = compensate_rode(args, attachment->slot);
    Reddo2dEditVertices *const set = args->vertices_out;
    from->slots[attachment->slot].attachment = at;
    const int taken = EMBED_CALL(reddo2d_edit_vertices_taken, Reddo2dEditCfg, .pose_read = from,
                                 .slot = attachment->slot, .vertices_out = set);
    from->slots[attachment->slot].attachment = shown;
    const Reddo2dEditItem *const item =
        compensate_item(args, (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? attachment->parent : at);
    if (taken && (item != EMBED_NULL))
    {
        compensate_vertices_changed(args, item, rode);
    }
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
            const unsigned int bone = weighted ? set->bone[weight + each] : own;
            compensate_place(&from->bones[weighted ? bone : rode], &to->bones[bone],
                             &set->number[number + (weighted ? (1u + (3u * each)) : 0u)]);
        }
        number += size;
        weight += weighted ? bones : 0u;
    }
    return taken;
}

// The first bone from `at` on that the write takes: a changed bone, or a child bone of one with Bones on. A bone that
// stays the same is among them. Thus each move of a drag writes the same statements. The count of the bones for none
static unsigned int compensate_bone_next(const Reddo2dEditCfg *args, unsigned int at)
{
    const Reddo2dSkeleton *const skeleton = args->poses[0].skeleton;
    const unsigned int count = skeleton->count.bones;
    const int children = (args->options & REDDO2D_COMPENSATE_BONES) != 0u;
    unsigned int next = at;
    while ((next < count) && !edit_bone_picked(args->vertex_picks, next) &&
           !(children && edit_bone_picked(args->vertex_picks, skeleton->bones[next].parent)))
    {
        next += 1u;
    }
    return next;
}

// 1 where a bone of the write carries the attachment `at`. With slots that go to another bone, a bone with no change
// carries those slots alone. An attachment that goes to another `slot` goes alone
static int compensate_carries(const Reddo2dEditCfg *args, unsigned int at)
{
    const Reddo2dSkeleton *const skeleton = args->poses[0].skeleton;
    const unsigned int slot = skeleton->attachments[at].slot;
    const unsigned int bone = skeleton->slots[slot].bone;
    const int stays = (args->bones != EMBED_NULL) && (args->bones[slot] == bone) && (args->changed_read[bone] == 0u);
    const int other = ((args->options & REDDO2D_COMPENSATE_ALONE) != 0u) && (at != args->attachment);
    return edit_bone_picked(args->vertex_picks, bone) && !stays && !other;
}

// the first attachment from `at` on that has its own change or that a changed bone carries, or the count of the
// attachments
static unsigned int compensate_attachment_next(const Reddo2dEditCfg *args, unsigned int at)
{
    const Reddo2dSkeleton *const skeleton = args->poses[0].skeleton;
    const unsigned int count = skeleton->count.attachments;
    unsigned int next = ((args->options & REDDO2D_COMPENSATE_IMAGES) != 0u) ? at : count;
    while ((next < count) && !compensate_carries(args, next))
    {
        next += 1u;
    }
    for (unsigned int each = 0u; each < args->count; each += 1u)
    {
        const unsigned int own = args->items_read[each].attachment;
        next = ((own >= at) && (own < next)) ? own : next;
    }
    return next;
}

// The block of a mesh, the text of `args`, into `cell` with the rotation and the scale of `item` in its statement. The
// cell has `room` bytes. The answer is the length of the block there, 0 where the statement stays as it is
static embed_word compensate_headed(const Reddo2dEditCfg *args, const Reddo2dEditItem *item, char *cell,
                                    embed_word room)
{
    const char *const next = EMBED_CALL(memor.chr, MemoriaCfg, .src = args->text, .val = '\n', .bytes = args->length);
    const embed_word bytes = (next != EMBED_NULL) ? (embed_word)(next - args->text) : args->length;
    const float wrapped = pose_wrapped(item->to.rotation);
    const float transform[3] = {wrapped, item->to.scale_x, item->to.scale_y};
    VerbaLinea made = mmgr_line_over(cell, room);
    // a statement of a text under REDDO2D_FILE_BYTES fits an unsigned int
    if (!EMBED_CALL(reddo2d_edit_mesh.transformed, Reddo2dEditCfg, .text = args->text, .length = (unsigned int)bytes,
                    .transform_read = transform, .out = &made))
    {
        return 0u;
    }
    (void)mmgr_line_put_n(&made, args->text + bytes, args->length - bytes);
    return (mmgr_line_ok(&made) != EMBED_FALSE) ? made.at : 0u;
}

// The block of an attachment with vertices, the text of `args`, onto `out` with the vertices of `vertices_out`. A mesh
// takes the rotation and the scale of `item` too, EMBED_NULL for no change of its own. 1, or 0 for no room
static int compensate_block(const Reddo2dEditCfg *args, const Reddo2dEditItem *item)
{
    const unsigned int turns = REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) |
                               REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y);
    const int heads = (item != EMBED_NULL) && ((item->changed & turns) != 0u) &&
                      (args->vertices_out->type == REDDO2D_ATTACHMENT_MESH);
    const embed_word room = (embed_word)args->length + COMPENSATE_ADDS;
    char *const cell = heads ? g_platform_guard->temporary_buf_alloc(room, args->owner) : EMBED_NULL;
    if (heads && (cell == EMBED_NULL))
    {
        return 0;
    }
    const embed_word headed = heads ? compensate_headed(args, item, cell, room) : 0u;
    unsigned int lines = 0u;
    const int written =
        EMBED_CALL(reddo2d_edit_vertices_written, Reddo2dEditCfg, .text = (headed != 0u) ? cell : args->text,
                   // a block of a text under REDDO2D_FILE_BYTES fits an unsigned int
                   .length = (headed != 0u) ? (unsigned int)headed : args->length, .line = 1u,
                   .skeleton_read = args->poses[0].skeleton, .vertices_read = args->vertices_out, .out = args->out,
                   .lines_out = &lines);
    if (cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, args->owner);
    }
    mmgr_line_ch(args->out, '\n');
    return written;
}

// The attachment `at` onto `out` from its lines, the text of `args`. An attachment that stays the same keeps its text
static int compensate_attachment(const Reddo2dEditCfg *args, unsigned int at)
{
    const Reddo2dPose *const from = &args->poses[0];
    const Reddo2dPose *const to = &args->poses[1];
    const unsigned int slot = from->skeleton->attachments[at].slot;
    const unsigned int bone = from->skeleton->slots[slot].bone;
    const unsigned int rode = compensate_rode(args, slot);
    const Reddo2dEditItem *const item = compensate_item(args, at);
    const int kept = ((args->options & REDDO2D_COMPENSATE_IMAGES) != 0u) && edit_bone_picked(args->vertex_picks, bone);
    const int carries = kept && compensate_whole(&from->bones[rode]) && compensate_whole(&to->bones[bone]);
    Reddo2dEditDrag drag;
    if (EMBED_CALL(reddo2d_edit_region_begun, Reddo2dEditCfg, .pose_read = from, .attachment = at, .drag = &drag))
    {
        const Reddo2dPoseValues own = (item != EMBED_NULL) ? item->to : drag.local;
        if ((item != EMBED_NULL) || (rode != bone))
        {
            EMBED_CALL(reddo2d_edit_region_placed, Reddo2dEditCfg, .pose_read = from, .bone = rode, .values_read = &own,
                       .drag = &drag);
        }
        const PoseMatrix world = {.a = drag.world.a,
                                  .b = drag.world.b,
                                  .c = drag.world.c,
                                  .d = drag.world.d,
                                  .x = drag.world.x,
                                  .y = drag.world.y};
        Reddo2dPoseValues values = drag.local;
        const unsigned int carried =
            carries ? compensate_carried(compensate_matrix(&from->bones[rode]), compensate_matrix(&to->bones[bone]),
                                         world, &drag.local, COMPENSATE_REGION, &values)
                    : 0u;
        EditWalk walk = {.line = 1u};
        return edit_walk_statement(args, &walk, &values, carried | ((item != EMBED_NULL) ? item->changed : 0u));
    }
    // the vertices of a linked mesh stand in the block of its parent
    if ((from->skeleton->attachments[at].type == REDDO2D_ATTACHMENT_LINKEDMESH) ||
        !compensate_vertices(args, at, carries))
    {
        (void)mmgr_line_put_n(args->out, args->text, args->length);
        return 1;
    }
    return compensate_block(args, item);
}

int reddo2d_edit_compensation_deformed(const Reddo2dEditCfg *args)
{
    const Reddo2dPose *const from = &args->poses[0];
    const Reddo2dPose *const to = &args->poses[1];
    const unsigned int at = args->attachment;
    const Reddo2dAttachment *const attachment = &from->skeleton->attachments[at];
    const unsigned int bone = from->skeleton->slots[attachment->slot].bone;
    const int carries =
        ((args->options & REDDO2D_COMPENSATE_IMAGES) != 0u) && edit_bone_picked(args->vertex_picks, bone) &&
        compensate_whole(&from->bones[compensate_rode(args, attachment->slot)]) && compensate_whole(&to->bones[bone]);
    const unsigned int source = (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? attachment->parent : at;
    return (from->slots[attachment->slot].attachment == at) &&
           (carries || (compensate_item(args, source) != EMBED_NULL)) && compensate_vertices(args, at, carries);
}

// The things of the write in the order of the text: the bones and the attachments, each table from its next one on
typedef struct
{
    unsigned int bone;
    unsigned int attachment;
} CompensateNext;

// The next thing of the write into `bone_out` or `attachment_out`, REDDO2D_NONE in the other one. Its lines are the
// answer, from 0 to 0 after the last. The body of an attachment with vertices goes with its statement
static TreeSpan compensate_next(const Reddo2dEditCfg *args, CompensateNext *next, unsigned int *bone_out,
                                unsigned int *attachment_out)
{
    const Reddo2dSkeleton *const skeleton = args->poses[0].skeleton;
    next->bone = compensate_bone_next(args, next->bone);
    next->attachment = compensate_attachment_next(args, next->attachment);
    const int bone = next->bone < skeleton->count.bones;
    const Reddo2dAttachment *const attachment =
        (next->attachment < skeleton->count.attachments) ? &skeleton->attachments[next->attachment] : EMBED_NULL;
    *bone_out = REDDO2D_NONE;
    *attachment_out = REDDO2D_NONE;
    if (bone && ((attachment == EMBED_NULL) || (skeleton->bones[next->bone].line < attachment->line)))
    {
        const unsigned int line = skeleton->bones[next->bone].line;
        *bone_out = next->bone;
        next->bone += 1u;
        return (TreeSpan){.line = line, .last = line};
    }
    if (attachment == EMBED_NULL)
    {
        return (TreeSpan){.line = 0u, .last = 0u};
    }
    *attachment_out = next->attachment;
    next->attachment += 1u;
    // the shapes of a region stay
    return (TreeSpan){.line = attachment->line,
                      .last =
                          (attachment->type == REDDO2D_ATTACHMENT_REGION) ? attachment->line : attachment->end_line};
}

int reddo2d_edit_compensation_written(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->poses[0].skeleton;
    const embed_word most = (embed_word)skeleton->count.bones + skeleton->count.attachments;
    TreeSpans spans = {.span =
                           g_platform_guard->temporary_buf_alloc((most + 1u) * EMBED_SIZEOF(TreeSpan), args->owner)};
    if (spans.span == EMBED_NULL)
    {
        return 0;
    }
    unsigned int bone = REDDO2D_NONE;
    unsigned int attachment = REDDO2D_NONE;
    CompensateNext next = {0u, 0u};
    for (TreeSpan span = compensate_next(args, &next, &bone, &attachment); span.line != 0u;
         span = compensate_next(args, &next, &bone, &attachment))
    {
        spans.span[spans.count] = span;
        spans.count += 1u;
    }
    int written = (spans.count != 0u) && tree_spans_read(args, &spans);
    next = (CompensateNext){0u, 0u};
    for (unsigned int at = 0u; written && (at < spans.count); at += 1u)
    {
        const TreeSpan span = spans.span[at];
        Reddo2dSkeletonPiece piece = {
            .line = span.line, .out = (span.last - span.line) + 1u, .from = statement_put_bytes(args->out)};
        Reddo2dEditCfg own = *args;
        own.text = spans.text + span.at;
        own.length = span.end - span.at;
        (void)compensate_next(args, &next, &bone, &attachment);
        EditWalk walk = {.line = 1u};
        written = (bone != REDDO2D_NONE)
                      ? edit_walk_statement(&own, &walk, &args->poses[1].bones[bone].local, args->changed_read[bone])
                      : compensate_attachment(&own, attachment);
        piece.bytes = statement_put_bytes(args->out) - piece.from;
        written = written && platform_array_appended(args->pieces_out, &piece);
    }
    if (written)
    {
        *args->lines_out = spans.span[0].line;
        args->places_out[0] = spans.span[0].line;
        args->places_out[1] = spans.span[spans.count - 1u].last + 1u;
    }
    if (spans.text != EMBED_NULL)
    {
        g_platform_guard->buf_release(spans.text, args->owner);
    }
    g_platform_guard->buf_release(spans.span, args->owner);
    return written && (mmgr_line_ok(args->out) != EMBED_FALSE);
}
