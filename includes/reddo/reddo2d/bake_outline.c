// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_outline.c: the outlines of a frame, as the editor of Spine draws a path, a `boundingbox`, a clip, a mesh and a
// region over the frame. The outline of a region is the four corners of its image. A `slot` has an outline where a skin
// gives it one of those attachments. Each frame holds one outline for each such `slot`, in the order of the `slot`
// records, and the room of the vertices of each `slot` stays the same.
//
// The vertices of an outline are its world places in the pose (pose_mesh.c), times the scale of the bake. They are in
// the pixels of the frame before its trim, as the bones are
#include "bake.h"

#include "../../base/arith/arith.h"
#include "cellularum_laboro/cellularum_laboro.h"

// the corners of the image of a region
#define OUTLINE_CORNERS 4u

// whether the type `type` of an attachment draws an outline
static int outline_typed(unsigned int type)
{
    return (type == REDDO2D_ATTACHMENT_PATH) || (type == REDDO2D_ATTACHMENT_BOUNDINGBOX) ||
           (type == REDDO2D_ATTACHMENT_CLIPPING) || (type == REDDO2D_ATTACHMENT_MESH) ||
           (type == REDDO2D_ATTACHMENT_LINKEDMESH) || (type == REDDO2D_ATTACHMENT_REGION);
}

// The four corners of the image of the region `at` into `places`, as places in the world, x and y of each. The first is
// its left top corner, and the others follow round it. A region that leaves out its size takes the size of its image,
// and a region of inline shapes the box of those. The answer is the count of the corners, 0 for a region whose image
// has no size
static unsigned int outline_region(const Reddo2dBakeCfg *args, unsigned int at, float *places)
{
    static const double s_corners[8] = {-0.5, -0.5, 0.5, -0.5, 0.5, 0.5, -0.5, 0.5};
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAttachment *const region = &skeleton->attachments[at];
    const Reddo2dBakeImage *const image =
        ((args->images_read != EMBED_NULL) && (at < args->images)) ? &args->images_read[at] : EMBED_NULL;
    // the images of an older text can stand at other places
    const int own = (image != EMBED_NULL) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = image->name,
                                                        .other = region->path, .cap = REDDO2D_CHAIN_BYTES);
    const int wide = (region->given & (1u << REDDO2D_ATTACHMENT_WIDTH)) != 0u;
    const int tall = (region->given & (1u << REDDO2D_ATTACHMENT_HEIGHT)) != 0u;
    const double *const value = region->value;
    const int drawn = own && !(wide && tall) && (image->box[2] > 0.0f) && (image->box[3] > 0.0f);
    const double size[2] = {wide ? value[REDDO2D_ATTACHMENT_WIDTH] : (own ? (double)image->width : 0.0),
                            tall ? value[REDDO2D_ATTACHMENT_HEIGHT] : (own ? (double)image->height : 0.0)};
    const double width = drawn ? (double)image->box[2] : size[0];
    const double height = drawn ? (double)image->box[3] : size[1];
    // the middle of an image is the place of the region, and inline shapes keep their own places
    const double middle[2] = {drawn ? ((double)image->box[0] + (0.5 * width)) : 0.0,
                              drawn ? ((double)image->box[1] + (0.5 * height)) : 0.0};
    if ((width <= 0.0) || (height <= 0.0))
    {
        return 0u;
    }
    const double turn = value[REDDO2D_ATTACHMENT_ROTATION] * (ARITH_PI / 180.0);
    const double cosine = arith_cos(turn);
    const double sine = arith_sin(turn);
    const Reddo2dPoseBone *const bone = &args->pose_read->bones[skeleton->slots[region->slot].bone];
    for (unsigned int corner = 0u; corner < OUTLINE_CORNERS; corner += 1u)
    {
        const double across = (middle[0] + (s_corners[2u * corner] * width)) * value[REDDO2D_ATTACHMENT_SCALE_X];
        const double down = (middle[1] + (s_corners[(2u * corner) + 1u] * height)) * value[REDDO2D_ATTACHMENT_SCALE_Y];
        // the places of a region are far inside the range of a float
        const float x = (float)(value[REDDO2D_ATTACHMENT_X] + (cosine * across) - (sine * down));
        const float y = (float)(value[REDDO2D_ATTACHMENT_Y] + (sine * across) + (cosine * down));
        places[2u * corner] = bone->world_x + (bone->a * x) + (bone->b * y);
        places[(2u * corner) + 1u] = bone->world_y + (bone->c * x) + (bone->d * y);
    }
    return OUTLINE_CORNERS;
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
        const unsigned int least = (attachment->type == REDDO2D_ATTACHMENT_REGION) ? OUTLINE_CORNERS : 1u;
        // a linked mesh has the vertices of its parent, which can stand in another `slot`
        const unsigned int own = (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH)
                                     ? skeleton->attachments[attachment->parent].vertices
                                     : attachment->vertices;
        const unsigned int vertices = (own > least) ? own : least;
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
        const Reddo2dAttachment *const attachment = (at != REDDO2D_NONE) ? &skeleton->attachments[at] : EMBED_NULL;
        const int shown = (attachment != EMBED_NULL) && outline_typed(attachment->type);
        // a linked mesh has the vertices of its parent, and its outline is that of a mesh
        const int linked = shown && (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH);
        float *const places = args->places_out + (2u * first);
        const int region = shown && (attachment->type == REDDO2D_ATTACHMENT_REGION);
        const unsigned int corners = region ? outline_region(args, at, places) : 0u;
        const unsigned int count = (shown && !region)
                                       ? EMBED_CALL(reddo2d_pose.vertices, Reddo2dPoseCfg, .pose_read = pose,
                                                    .slot = slot, .positions_out = places, .room = 2u * most[slot])
                                       : corners;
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
