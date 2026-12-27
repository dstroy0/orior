// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_mesh.c: the world places of the vertices of an attachment, as VertexAttachment.computeWorldVertices of the
// runtimes of Spine gives them. The attachment is a mesh, a path, a `boundingbox` or a clip. A vertex with no weights
// goes through the matrix of the bone of its `slot`. A vertex with weights is the sum of its place through the matrix
// of each of its bones, by the weight of the bone.
//
// The deform key of the `slot` adds to x and y of each vertex or of each weight before the matrix. The value goes from
// the key to the next key by the share that the animation put. A value that a key does not give is 0. The numbers that
// an editor holds for the `slot` take the place of both
#include "pose.h"

#include "memoria_operor/memoria_operor.h"

// The deform of a `slot`: the key and the next key, and the share of the way between them. The key is EMBED_NULL where
// the `slot` has no deform
typedef struct
{
    const Reddo2dSkeleton *skeleton;
    const Reddo2dKey *key;
    const Reddo2dKey *next;
    float share;
} PoseDeform;

// the value of the key `key` at the place `place` among the values of the vertices of its mesh, 0 outside its run
static float pose_offset(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key, unsigned int place)
{
    // the offset and the count of a key are whole numbers that the read keeps inside the values of its mesh
    const unsigned int offset = (unsigned int)key->value[REDDO2D_DEFORM_OFFSET];
    const unsigned int count = (unsigned int)key->value[REDDO2D_DEFORM_COUNT];
    const unsigned int first = (unsigned int)key->value[REDDO2D_DEFORM_FIRST];
    return ((place >= offset) && ((place - offset) < count)) ? skeleton->numbers[first + (place - offset)] : 0.0f;
}

// the value of the deform at the place `place`, from the key to the next key by the share
static float pose_deform_at(const PoseDeform *deform, unsigned int place)
{
    if (deform->key == EMBED_NULL)
    {
        return 0.0f;
    }
    const float from = pose_offset(deform->skeleton, deform->key, place);
    return (deform->next == EMBED_NULL)
               ? from
               : (from + ((pose_offset(deform->skeleton, deform->next, place) - from) * deform->share));
}

// The attachment with vertices of the `slot` `slot` of the pose: its own attachment, or the parent of a linked mesh.
// The answer is EMBED_NULL where the attachment has no vertices
static const Reddo2dAttachment *pose_mesh_of(const Reddo2dPose *pose, unsigned int slot)
{
    const unsigned int at = pose->slots[slot].attachment;
    if (at == REDDO2D_NONE)
    {
        return EMBED_NULL;
    }
    const Reddo2dAttachment *const attachment = &pose->skeleton->attachments[at];
    if (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH)
    {
        return &pose->skeleton->attachments[attachment->parent];
    }
    const unsigned int type = attachment->type;
    const int vertexed = (type == REDDO2D_ATTACHMENT_MESH) || (type == REDDO2D_ATTACHMENT_PATH) ||
                         (type == REDDO2D_ATTACHMENT_BOUNDINGBOX) || (type == REDDO2D_ATTACHMENT_CLIPPING);
    return vertexed ? attachment : EMBED_NULL;
}

// the deform of the `slot` `slot` of the pose, with no key where the `slot` has no deform
static PoseDeform pose_deform_made(const Reddo2dPose *pose, unsigned int slot)
{
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const Reddo2dPoseSlot *const held = &pose->slots[slot];
    const int deformed = (held->deform_key != REDDO2D_NONE) && (held->numbers == EMBED_NULL);
    return (PoseDeform){
        .skeleton = skeleton,
        .key = deformed ? &skeleton->keys[held->deform_key] : EMBED_NULL,
        .next = (deformed && (held->deform_share != 0.0f)) ? &skeleton->keys[held->deform_key + 1u] : EMBED_NULL,
        .share = held->deform_share,
    };
}

int reddo2d_pose_deformed(const Reddo2dPoseCfg *args)
{
    const Reddo2dPose *const pose = args->pose_read;
    const Reddo2dAttachment *const mesh = pose_mesh_of(pose, args->slot);
    if ((mesh == EMBED_NULL) || (mesh->numbers > args->room))
    {
        return 0;
    }
    const PoseDeform deform = pose_deform_made(pose, args->slot);
    float *const numbers = args->positions_out;
    if (pose->slots[args->slot].numbers != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = numbers, .src = pose->slots[args->slot].numbers,
                   .bytes = (embed_word)mesh->numbers * EMBED_SIZEOF(float));
        return 1;
    }
    if (mesh->weighted == 0u)
    {
        for (unsigned int at = 0u; at < (2u * mesh->vertices); at += 1u)
        {
            numbers[at] += pose_deform_at(&deform, at);
        }
        return 1;
    }
    unsigned int read = 0u;
    unsigned int weight = 0u;
    for (unsigned int vertex = 0u; vertex < mesh->vertices; vertex += 1u)
    {
        // the count of the bones of a vertex is a whole number that the read keeps from 1 to 7
        const unsigned int bones = (unsigned int)numbers[read];
        read += 1u;
        for (unsigned int each = 0u; each < bones; each += 1u)
        {
            numbers[read] += pose_deform_at(&deform, 2u * weight);
            numbers[read + 1u] += pose_deform_at(&deform, (2u * weight) + 1u);
            read += 3u;
            weight += 1u;
        }
    }
    return 1;
}

unsigned int reddo2d_pose_vertices(const Reddo2dPoseCfg *args)
{
    const Reddo2dPose *const pose = args->pose_read;
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const Reddo2dAttachment *const mesh = pose_mesh_of(pose, args->slot);
    if ((mesh == EMBED_NULL) || ((2u * mesh->vertices) > args->room))
    {
        return 0u;
    }
    const PoseDeform deform = pose_deform_made(pose, args->slot);
    const float *const held = pose->slots[args->slot].numbers;
    const float *const numbers = (held != EMBED_NULL) ? held : &skeleton->numbers[mesh->first_number];
    float *const out = args->positions_out;
    if (mesh->weighted == 0u)
    {
        const Reddo2dPoseBone *const bone = &pose->bones[skeleton->slots[args->slot].bone];
        for (unsigned int at = 0u; at < (2u * mesh->vertices); at += 2u)
        {
            const float x = numbers[at] + pose_deform_at(&deform, at);
            const float y = numbers[at + 1u] + pose_deform_at(&deform, at + 1u);
            out[at] = (bone->a * x) + (bone->b * y) + bone->world_x;
            out[at + 1u] = (bone->c * x) + (bone->d * y) + bone->world_y;
        }
        return mesh->vertices;
    }
    unsigned int read = 0u;
    unsigned int weight = 0u;
    for (unsigned int vertex = 0u; vertex < mesh->vertices; vertex += 1u)
    {
        // the count of the bones of a vertex is a whole number that the read keeps from 1 to 7
        const unsigned int bones = (unsigned int)numbers[read];
        read += 1u;
        float world_x = 0.0f;
        float world_y = 0.0f;
        for (unsigned int each = 0u; each < bones; each += 1u)
        {
            const unsigned int link = skeleton->links[mesh->first_link + weight];
            const Reddo2dPoseBone *const bone = &pose->bones[REDDO2D_SKELETON_INDEX(link)];
            const float x = numbers[read] + pose_deform_at(&deform, 2u * weight);
            const float y = numbers[read + 1u] + pose_deform_at(&deform, (2u * weight) + 1u);
            const float share = numbers[read + 2u];
            world_x += ((bone->a * x) + (bone->b * y) + bone->world_x) * share;
            world_y += ((bone->c * x) + (bone->d * y) + bone->world_y) * share;
            read += 3u;
            weight += 1u;
        }
        out[2u * vertex] = world_x;
        out[(2u * vertex) + 1u] = world_y;
    }
    return mesh->vertices;
}
