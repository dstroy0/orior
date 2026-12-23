// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_outline.c: the outlines of a frame, as the editor of Spine draws a path, a `boundingbox`, a clip and a mesh over
// the frame. A `slot` has an outline where a skin gives it one of those attachments. Each frame holds one outline for
// each such `slot`, in the order of the `slot` records, and the room of the vertices of each `slot` stays the same.
//
// The vertices of an outline are its world places in the pose (pose_mesh.c), times the scale of the bake. They are in
// the pixels of the frame before its trim, as the bones are
#include "bake.h"

// whether the type `type` of an attachment draws an outline
static int outline_typed(unsigned int type)
{
    return (type == REDDO2D_ATTACHMENT_PATH) || (type == REDDO2D_ATTACHMENT_BOUNDINGBOX) ||
           (type == REDDO2D_ATTACHMENT_CLIPPING) || (type == REDDO2D_ATTACHMENT_MESH) ||
           (type == REDDO2D_ATTACHMENT_LINKEDMESH);
}

// The most vertices of the outlines of each `slot` of `skeleton` into `most`, 0 for a `slot` with none. A `slot` with
// an outline of no vertices takes 1, as it still has an outline
static void outline_most_found(const Reddo2dSkeleton *skeleton, unsigned int *most)
{
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        most[at] = 0u;
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const unsigned int vertices = (attachment->vertices > 1u) ? attachment->vertices : 1u;
        const unsigned int kept = most[attachment->slot];
        most[attachment->slot] = (outline_typed(attachment->type) && (vertices > kept)) ? vertices : kept;
    }
}

unsigned int reddo2d_bake_outline_room(const Reddo2dBakeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int most[REDDO2D_SLOTS];
    outline_most_found(skeleton, most);
    unsigned int count = 0u;
    unsigned int room = 0u;
    for (unsigned int at = 0u; at < skeleton->count.slots; at += 1u)
    {
        count += (most[at] != 0u) ? 1u : 0u;
        room += most[at];
    }
    *args->count_out = count;
    return room;
}

void reddo2d_bake_outlined(const Reddo2dBakeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dPose *const pose = args->pose_read;
    unsigned int most[REDDO2D_SLOTS];
    outline_most_found(skeleton, most);
    // a whole scale is small, and a float holds it whole
    const float scale = (args->scale == 0u) ? 1.0f : (float)args->scale;
    unsigned int outline = 0u;
    unsigned int first = 0u;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        if (most[slot] == 0u)
        {
            continue;
        }
        const unsigned int at = pose->slots[slot].attachment;
        const Reddo2dAttachment *const attachment = (at != REDDO2D_NONE) ? &skeleton->attachments[at] : NULL;
        const int shown = (attachment != NULL) && outline_typed(attachment->type);
        // a linked mesh has the vertices of its parent in the same `slot`, and its outline is that of a mesh
        const int linked = shown && (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH);
        float *const places = args->places_out + (2u * first);
        const unsigned int count = shown ? EMBED_CALL(reddo2d_pose.vertices, Reddo2dPoseCfg, .pose_read = pose,
                                                      .slot = slot, .positions_out = places, .room = 2u * most[slot])
                                         : 0u;
        for (unsigned int place = 0u; place < (2u * count); place += 1u)
        {
            places[place] *= scale;
        }
        // a color of an attachment is 32 bits in a double, and a truth is 0 or 1
        args->outlines_out[outline] =
            (Reddo2dBakeOutline){.slot = slot,
                                 .attachment = shown ? at : REDDO2D_NONE,
                                 .type = linked ? REDDO2D_ATTACHMENT_MESH : (shown ? attachment->type : REDDO2D_NONE),
                                 .closed = (shown && (attachment->value[REDDO2D_ATTACHMENT_CLOSED] != 0.0)) ? 1u : 0u,
                                 .color = shown ? (unsigned int)attachment->value[REDDO2D_ATTACHMENT_COLOR] : 0u,
                                 .first = first,
                                 .count = count};
        outline += 1u;
        first += most[slot];
    }
}
