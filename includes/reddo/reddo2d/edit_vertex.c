// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_vertex.c: the take, the find and the drag of the vertices of a path, a `boundingbox` and a clip, as the editor
// of Spine moves them. The drag finds the world place of each vertex first. The move of each vertex then goes back
// through the inverse of the matrix of each of its bones.
//
// A vertex with weights adds the move to its place on each of its bones. Its weights add to 1. Thus the vertex moves
// by the move in the world
#include "edit_internal.h"
#include "memoria_operor/memoria_operor.h"

// the least size of a matrix or of a handle that a tool divides by
#define EDIT_VERTEX_SMALL 0.000001f
// the least offset that a deform key keeps, half of the last place of its numbers
#define EDIT_VERTEX_MOVED 0.005f

// the bit of the vertex `vertex` in the words `picks`
static int edit_vertex_picked(const unsigned long long *picks, unsigned int vertex)
{
    return ((picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL;
}

unsigned int edit_vertex_size(const Reddo2dEditVertices *set, unsigned int number)
{
    // the count of the bones of a vertex is a whole number from 1 to REDDO2D_VERTEX_BONES that the read keeps
    return (set->weighted != 0u) ? (1u + (3u * (unsigned int)set->number[number])) : 2u;
}

void edit_vertices_emptied(Reddo2dEditVertices *to, const Reddo2dEditVertices *from)
{
    to->slot = from->slot;
    to->attachment = from->attachment;
    to->type = from->type;
    to->weighted = from->weighted;
    to->closed = from->closed;
    to->constant = from->constant;
    to->lengths = from->lengths;
    to->vertices = 0u;
    to->numbers = 0u;
    to->weights = 0u;
    to->binds = from->binds;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to->bind_bone, .src = from->bind_bone,
               .bytes = EMBED_SIZEOF(to->bind_bone));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to->bind, .src = from->bind, .bytes = EMBED_SIZEOF(to->bind));
}

void edit_binds_taken(Reddo2dEditVertices *set, const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *attachment)
{
    set->binds = attachment->binds;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = set->bind, .src = &skeleton->numbers[attachment->first_bind],
               .bytes = (embed_word)attachment->binds * REDDO2D_BIND_NUMBERS * EMBED_SIZEOF(float));
    for (unsigned int at = 0u; at < attachment->binds; at += 1u)
    {
        set->bind_bone[at] = REDDO2D_SKELETON_INDEX(skeleton->links[attachment->first_bind_link + at]);
    }
}

int edit_vertex_put(Reddo2dEditVertices *to, const Reddo2dEditVertices *from, unsigned int vertex, unsigned int number,
                    unsigned int weight)
{
    const unsigned int size = edit_vertex_size(from, number);
    const unsigned int bones = (from->weighted != 0u) ? ((size - 1u) / 3u) : 0u;
    if ((to->vertices == REDDO2D_EDIT_VERTICES) || ((to->numbers + size) > REDDO2D_EDIT_NUMBERS) ||
        ((to->weights + bones) > REDDO2D_EDIT_WEIGHTS))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &to->number[to->numbers], .src = &from->number[number],
               .bytes = size * EMBED_SIZEOF(float));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &to->bone[to->weights], .src = &from->bone[weight],
               .bytes = bones * EMBED_SIZEOF(unsigned int));
    to->world[2u * to->vertices] = from->world[2u * vertex];
    to->world[(2u * to->vertices) + 1u] = from->world[(2u * vertex) + 1u];
    to->vertices += 1u;
    to->numbers += size;
    to->weights += bones;
    return 1;
}

// The move `move_x`, `move_y` in the world added to the place `local` on the bone `bone`, through the inverse of its
// matrix. A bone whose matrix has no inverse takes no move
static void edit_vertex_local_moved(const Reddo2dPoseBone *bone, float move_x, float move_y, float *local)
{
    const float scale = (bone->a * bone->d) - (bone->b * bone->c);
    if (arith_abs_f32(scale) < EDIT_VERTEX_SMALL)
    {
        return;
    }
    const float inverse = 1.0f / scale;
    local[0] += ((bone->d * move_x) - (bone->b * move_y)) * inverse;
    local[1] += ((bone->a * move_y) - (bone->c * move_x)) * inverse;
}

void edit_vertex_shifted(Reddo2dEditVertices *set, const Reddo2dPose *pose, unsigned int vertex, unsigned int number,
                         unsigned int weight, float x, float y)
{
    const float move_x = x - set->world[2u * vertex];
    const float move_y = y - set->world[(2u * vertex) + 1u];
    set->world[2u * vertex] = x;
    set->world[(2u * vertex) + 1u] = y;
    if (set->weighted == 0u)
    {
        const Reddo2dPoseBone *const bone = &pose->bones[pose->skeleton->slots[set->slot].bone];
        edit_vertex_local_moved(bone, move_x, move_y, &set->number[number]);
        return;
    }
    // the count of the bones of a vertex is a whole number from 1 to REDDO2D_VERTEX_BONES that the read keeps
    const unsigned int bones = (unsigned int)set->number[number];
    for (unsigned int each = 0u; each < bones; each += 1u)
    {
        edit_vertex_local_moved(&pose->bones[set->bone[weight + each]], move_x, move_y,
                                &set->number[number + 1u + (3u * each)]);
    }
}

int edit_vertices_read(const Reddo2dSkeleton *skeleton, unsigned int at, Reddo2dEditVertices *set)
{
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    const unsigned int type = attachment->type;
    const int vertexed = (type == REDDO2D_ATTACHMENT_PATH) || (type == REDDO2D_ATTACHMENT_BOUNDINGBOX) ||
                         (type == REDDO2D_ATTACHMENT_CLIPPING) || (type == REDDO2D_ATTACHMENT_MESH);
    if (!vertexed || (attachment->vertices > REDDO2D_EDIT_VERTICES) || (attachment->numbers > REDDO2D_EDIT_NUMBERS) ||
        (attachment->links > REDDO2D_EDIT_WEIGHTS))
    {
        return 0;
    }
    set->slot = attachment->slot;
    set->attachment = at;
    set->type = type;
    set->vertices = attachment->vertices;
    set->weighted = attachment->weighted;
    set->numbers = attachment->numbers;
    set->weights = attachment->links;
    set->closed = (attachment->value[REDDO2D_ATTACHMENT_CLOSED] != 0.0) ? 1u : 0u;
    set->constant = (attachment->value[REDDO2D_ATTACHMENT_CONSTANT_SPEED] != 0.0) ? 1u : 0u;
    set->lengths = (attachment->lengths != 0u) ? 1u : 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = set->number, .src = &skeleton->numbers[attachment->first_number],
               .bytes = attachment->numbers * EMBED_SIZEOF(float));
    for (unsigned int weight = 0u; weight < attachment->links; weight += 1u)
    {
        set->bone[weight] = REDDO2D_SKELETON_INDEX(skeleton->links[attachment->first_link + weight]);
    }
    edit_binds_taken(set, skeleton, attachment);
    return 1;
}

int reddo2d_edit_vertices_taken(const Reddo2dEditCfg *args)
{
    const Reddo2dPose *const pose = args->pose_read;
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    Reddo2dEditVertices *const set = args->vertices_out;
    const unsigned int shown = pose->slots[args->slot].attachment;
    if (shown == REDDO2D_NONE)
    {
        return 0;
    }
    // a linked mesh gives the vertices of its parent, and an edit of them goes to the parent
    const unsigned int at = (skeleton->attachments[shown].type == REDDO2D_ATTACHMENT_LINKEDMESH)
                                ? skeleton->attachments[shown].parent
                                : shown;
    if (!edit_vertices_read(skeleton, at, set))
    {
        return 0;
    }
    set->slot = args->slot;
    // the numbers take the deform of the pose, as the world places do
    (void)EMBED_CALL(reddo2d_pose.deformed, Reddo2dPoseCfg, .pose_read = pose, .slot = args->slot,
                     .positions_out = set->number, .room = REDDO2D_EDIT_NUMBERS);
    (void)EMBED_CALL(reddo2d_pose.vertices, Reddo2dPoseCfg, .pose_read = pose, .slot = args->slot,
                     .positions_out = set->world, .room = 2u * REDDO2D_EDIT_VERTICES);
    return 1;
}

void reddo2d_edit_vertices_deformed(const Reddo2dEditCfg *args)
{
    const Reddo2dEditVertices *const set = args->vertices_read;
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const float *const setup = &skeleton->numbers[skeleton->attachments[set->attachment].first_number];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = args->picks_out, .val = 0,
               .bytes = REDDO2D_EDIT_VERTEX_WORDS * EMBED_SIZEOF(unsigned long long));
    unsigned int number = 0u;
    for (unsigned int vertex = 0u; vertex < set->vertices; vertex += 1u)
    {
        const unsigned int size = edit_vertex_size(set, number);
        const unsigned int bones = (set->weighted != 0u) ? ((size - 1u) / 3u) : 1u;
        // x and y stand first, or after the count of the bones and then after each weight
        unsigned int place = number + ((set->weighted != 0u) ? 1u : 0u);
        unsigned long long moved = 0ULL;
        for (unsigned int each = 0u; each < bones; each += 1u)
        {
            // each truth is 0 or 1
            moved |= (unsigned long long)(arith_abs_f32(set->number[place] - setup[place]) >= EDIT_VERTEX_MOVED);
            moved |=
                (unsigned long long)(arith_abs_f32(set->number[place + 1u] - setup[place + 1u]) >= EDIT_VERTEX_MOVED);
            place += 3u;
        }
        args->picks_out[vertex / 64u] |= moved << (vertex % 64u);
        number += size;
    }
}

unsigned int reddo2d_edit_vertex_found(const Reddo2dEditCfg *args)
{
    const Reddo2dEditVertices *const set = args->vertices_read;
    float nearest = args->grip * args->grip;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int vertex = 0u; vertex < set->vertices; vertex += 1u)
    {
        const float across = set->world[2u * vertex] - args->x;
        const float down = set->world[(2u * vertex) + 1u] - args->y;
        const float far = (across * across) + (down * down);
        found = (far <= nearest) ? vertex : found;
        nearest = (far <= nearest) ? far : nearest;
    }
    return found;
}

int reddo2d_edit_vertices_begun(const Reddo2dEditCfg *args)
{
    Reddo2dEditVertexDrag *const drag = args->vertex_drag;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = drag->picks, .src = args->vertex_picks,
               .bytes = EMBED_SIZEOF(drag->picks));
    drag->from_x = args->x;
    drag->from_y = args->y;
    const int given = args->places_read != EMBED_NULL;
    drag->origin_given = given ? 1u : 0u;
    drag->origin[0] = given ? args->places_read[0] : 0.0f;
    drag->origin[1] = given ? args->places_read[1] : 0.0f;
    if (!EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = args->pose_read, .slot = args->slot,
                    .vertices_out = &drag->press))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_edit_vertices.softened, Reddo2dEditCfg, .places_read = drag->press.world,
               .count = drag->press.vertices, .options = drag->press.type, .vertex_picks = drag->picks,
               .soft_read = args->soft_read, .shares_out = drag->share);
    return 1;
}

// The handle `handle` of the knot `knot` moved by `move_x`, `move_y` into `places`. With Shift it moves along its own
// line from the knot. Without Alt, the handle `other` on the other side of the knot turns with it where the selection
// does not hold it
static void edit_vertex_handle_moved(const Reddo2dEditVertexDrag *drag, const unsigned int *at, float move_x,
                                     float move_y, unsigned int keep, float *places)
{
    const unsigned int knot = at[0];
    const unsigned int handle = at[1];
    const unsigned int other = at[2];
    const float *const world = drag->press.world;
    const float knot_x = world[2u * knot];
    const float knot_y = world[(2u * knot) + 1u];
    const float from_x = world[2u * handle] - knot_x;
    const float from_y = world[(2u * handle) + 1u] - knot_y;
    float to_x = from_x + move_x;
    float to_y = from_y + move_y;
    const float from_length = arith_hypot_f32(from_x, from_y);
    if (((keep & REDDO2D_EDIT_ANGLE) != 0u) && (from_length > EDIT_VERTEX_SMALL))
    {
        const float along = ((to_x * from_x) + (to_y * from_y)) / (from_length * from_length);
        to_x = from_x * along;
        to_y = from_y * along;
    }
    places[2u * handle] = knot_x + to_x;
    places[(2u * handle) + 1u] = knot_y + to_y;
    const float to_length = arith_hypot_f32(to_x, to_y);
    const float lengths = from_length * to_length;
    if (((keep & REDDO2D_EDIT_ALONE) != 0u) || edit_vertex_picked(drag->picks, other) || (lengths < EDIT_VERTEX_SMALL))
    {
        return;
    }
    const float cosine = ((from_x * to_x) + (from_y * to_y)) / lengths;
    const float sine = ((from_x * to_y) - (from_y * to_x)) / lengths;
    const float other_x = world[2u * other] - knot_x;
    const float other_y = world[(2u * other) + 1u] - knot_y;
    places[2u * other] = knot_x + ((cosine * other_x) - (sine * other_y));
    places[(2u * other) + 1u] = knot_y + ((sine * other_x) + (cosine * other_y));
}

// The new world place of each vertex of a path into `places`. A selected knot carries its two handles, and a
// selected handle moves by the rules of Spine. A knot and its handles with no selection move by their shares
static void edit_vertex_path_moved(const Reddo2dEditVertexDrag *drag, float move_x, float move_y, unsigned int keep,
                                   float *places)
{
    for (unsigned int knot = 1u; knot < drag->press.vertices; knot += 3u)
    {
        if (edit_vertex_picked(drag->picks, knot))
        {
            for (unsigned int vertex = knot - 1u; vertex <= (knot + 1u); vertex += 1u)
            {
                places[2u * vertex] += move_x;
                places[(2u * vertex) + 1u] += move_y;
            }
            continue;
        }
        const unsigned int handles[2][3] = {{knot, knot - 1u, knot + 1u}, {knot, knot + 1u, knot - 1u}};
        const int own = edit_vertex_picked(drag->picks, knot - 1u) || edit_vertex_picked(drag->picks, knot + 1u);
        for (unsigned int vertex = knot - 1u; !own && (vertex <= (knot + 1u)); vertex += 1u)
        {
            places[2u * vertex] += move_x * drag->share[vertex];
            places[(2u * vertex) + 1u] += move_y * drag->share[vertex];
        }
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            if (edit_vertex_picked(drag->picks, handles[side][1]))
            {
                edit_vertex_handle_moved(drag, handles[side], move_x, move_y, keep, places);
            }
        }
    }
}

void edit_vertices_placed(const Reddo2dEditCfg *args, const float *places)
{
    Reddo2dEditVertices *const set = args->vertices_out;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = set, .src = &args->vertex_drag_read->press,
               .bytes = EMBED_SIZEOF(Reddo2dEditVertices));
    edit_vertices_put_at(set, args->pose_read, places);
}

void edit_vertices_put_at(Reddo2dEditVertices *set, const Reddo2dPose *pose, const float *places)
{
    unsigned int number = 0u;
    unsigned int weight = 0u;
    for (unsigned int vertex = 0u; vertex < set->vertices; vertex += 1u)
    {
        // a move of a vertex keeps the count of its bones
        const unsigned int size = edit_vertex_size(set, number);
        edit_vertex_shifted(set, pose, vertex, number, weight, places[2u * vertex], places[(2u * vertex) + 1u]);
        number += size;
        weight += (set->weighted != 0u) ? ((size - 1u) / 3u) : 0u;
    }
}

void reddo2d_edit_vertices_moved(const Reddo2dEditCfg *args)
{
    const Reddo2dEditVertexDrag *const drag = args->vertex_drag_read;
    const Reddo2dEditVertices *const press = &drag->press;
    const float move_x = args->x - drag->from_x;
    const float move_y = args->y - drag->from_y;
    float places[2u * REDDO2D_EDIT_VERTICES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = places, .src = press->world,
               .bytes = 2u * press->vertices * EMBED_SIZEOF(float));
    if (press->type == REDDO2D_ATTACHMENT_PATH)
    {
        edit_vertex_path_moved(drag, move_x, move_y, args->keep, places);
    }
    else
    {
        for (unsigned int vertex = 0u; vertex < press->vertices; vertex += 1u)
        {
            places[2u * vertex] += move_x * drag->share[vertex];
            places[(2u * vertex) + 1u] += move_y * drag->share[vertex];
        }
    }
    edit_vertices_placed(args, places);
}
