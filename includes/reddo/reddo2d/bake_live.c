// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_live.c: the tables of a live skeleton (live.h). The capsules of each attachment come once, through the place
// of its keys, into the units of its bone. A curve goes into REDDO2D_LIVE_STEPS lines at even steps of its time.
//
// Each frame then keeps the joint of each `slot` of its pose and its draw order. A joint keeps the matrix of its bone
// from the root of the frame, in the units of the skeleton. The scale of the bake does not touch it.
//
// The rig of the ragdoll comes once, from the bones that draw. Each frame then keeps the place of each point of the rig
// and the length of each link
#include "../../base/arith/arith.h"
#include "bake_internal.h"
#include "memoria_operor/memoria_operor.h"

// the distance in the units of the skeleton inside which the origin of a bone shares the point of its parent
#define LIVE_NEAR 4.0

// a value of the units of the skeleton in 16.16, rounded
static embed_i32 live_fixed(float value)
{
    // a place or a scale of a skeleton is far inside the 16 bits of a whole part of 16.16
    return (embed_i32)arith_round_whole_f32(value * 65536.0f);
}

// The color 0xRRGGBBAA of a shape as BGRA multiplied by its alpha, each channel rounded as the compositor rounds it.
// The red and the blue go in the two 16-bit lanes of one word, and the green goes alone
static embed_u32 live_color(embed_u32 color)
{
    const embed_u32 alpha = color & 0xffu;
    const embed_u32 sides = (((color >> 8u) & 0x00ff00ffu) * alpha) + 0x00800080u;
    const embed_u32 green = (((color >> 16u) & 0xffu) * alpha) + 128u;
    return (alpha << 24u) | (((sides + ((sides >> 8u) & 0x00ff00ffu)) >> 8u) & 0x00ff00ffu) |
           (((green + (green >> 8u)) >> 8u) << 8u);
}

// The capsule from x0, y0 to x1, y1 of the radius `radius` and the color `color`, through the place `local` of the
// attachment, into `capsule`
static void live_capsule_put(Reddo2dLiveCapsule *capsule, const VectorTransform *local, const float *ends, float radius,
                             embed_u32 color)
{
    const float scale =
        arith_root_f32(arith_abs_f32((local->scale_x * local->scale_y) - (local->skew_x * local->skew_y)));
    capsule->x0 = live_fixed((local->scale_x * ends[0]) + (local->skew_x * ends[1]) + local->move_x);
    capsule->y0 = live_fixed((local->skew_y * ends[0]) + (local->scale_y * ends[1]) + local->move_y);
    capsule->x1 = live_fixed((local->scale_x * ends[2]) + (local->skew_x * ends[3]) + local->move_x);
    capsule->y1 = live_fixed((local->skew_y * ends[2]) + (local->scale_y * ends[3]) + local->move_y);
    capsule->radius = live_fixed(radius * scale);
    capsule->color = color;
}

// The point of the curve `number` at the time `time`: a quad of three points, or a cubic of four, into `point`
static void live_curve_point(const float *number, unsigned int cubic, float time, float *point)
{
    const float rest = 1.0f - time;
    const float quad[3] = {rest * rest, 2.0f * rest * time, time * time};
    const float cube[4] = {rest * rest * rest, 3.0f * rest * rest * time, 3.0f * rest * time * time,
                           time * time * time};
    const float *const weight = (cubic != 0u) ? cube : quad;
    const unsigned int points = (cubic != 0u) ? 4u : 3u;
    point[0] = 0.0f;
    point[1] = 0.0f;
    for (unsigned int at = 0u; at < points; at += 1u)
    {
        point[0] += weight[at] * number[2u * at];
        point[1] += weight[at] * number[(2u * at) + 1u];
    }
}

// The capsules of the stroke `shape` from `capsules`, through the place `local`. The answer is their count, as
// reddo2d_live_counted counts them
static unsigned int live_shape_made(Reddo2dLiveCapsule *capsules, const Reddo2dShape *shape,
                                    const VectorTransform *local)
{
    const float *const number = shape->number;
    const embed_u32 color = live_color(shape->color);
    const float pen = shape->stroke * 0.5f;
    switch (shape->kind)
    {
    case REDDO2D_SHAPE_LINE: {
        live_capsule_put(capsules, local, number, pen, color);
        return (shape->stroke > 0.0f) ? 1u : 0u;
    }
    case REDDO2D_SHAPE_QUAD:
    case REDDO2D_SHAPE_CUBIC: {
        const unsigned int cubic = (shape->kind == REDDO2D_SHAPE_CUBIC) ? 1u : 0u;
        float ends[4] = {number[0], number[1], 0.0f, 0.0f};
        for (unsigned int step = 1u; step <= REDDO2D_LIVE_STEPS; step += 1u)
        {
            // a step of a curve is a small whole number
            live_curve_point(number, cubic, (float)step / (float)REDDO2D_LIVE_STEPS, &ends[2]);
            live_capsule_put(&capsules[step - 1u], local, ends, pen, color);
            ends[0] = ends[2];
            ends[1] = ends[3];
        }
        return REDDO2D_LIVE_STEPS;
    }
    default: {
        const float ends[4] = {number[0], number[1], number[0], number[1]};
        live_capsule_put(capsules, local, ends, (shape->kind == REDDO2D_SHAPE_DOT) ? pen : number[2], color);
        return 1u;
    }
    }
}

// A rig as its make builds it: the rig, and whether a point did not fit. Then the drawn bones under each bone, the
// point at the origin of each bone, and the point at the end of each drawn bone. Last come the far end of the capsules
// of each bone and its square, 0 for a bone that draws nothing
typedef struct
{
    Reddo2dLiveRig *rig;
    unsigned int full;
    unsigned int below[REDDO2D_BONES];
    unsigned char origin[REDDO2D_BONES];
    unsigned char tip[REDDO2D_BONES];
    embed_i32 far[REDDO2D_BONES][2];
    embed_i64 reach[REDDO2D_BONES];
} LiveRig;

// A point of the rig on `bone` at `x`, `y` of the bone, linked to `parent`. The answer is its place, or
// REDDO2D_LIVE_NO_POINT where the rig is full, which `full` keeps
static unsigned int live_point_put(LiveRig *made, unsigned int bone, embed_i32 x, embed_i32 y, unsigned int parent)
{
    Reddo2dLiveRig *const rig = made->rig;
    const unsigned int at = rig->points;
    if (at == REDDO2D_LIVE_POINTS)
    {
        made->full = 1u;
        return REDDO2D_LIVE_NO_POINT;
    }
    // a bone and a point are below 256, which a byte holds
    rig->bone[at] = (unsigned char)bone;
    rig->parent[at] = (unsigned char)parent;
    rig->local[at][0] = x;
    rig->local[at][1] = y;
    rig->points = at + 1u;
    return at;
}

// Each end of the capsules of the attachment `at` kept as the far end of its bone, where it lies further out
static void live_far_kept(LiveRig *made, const Bake *bake, unsigned int at)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    const BakeRegion *const region = &bake->regions[at];
    const unsigned int bone = skeleton->slots[skeleton->attachments[at].slot].bone;
    const Reddo2dLiveCapsule *const capsules = bake->args->live->capsules;
    for (unsigned int capsule = region->first_capsule; capsule < (region->first_capsule + region->capsules);
         capsule += 1u)
    {
        const embed_i32 ends[4] = {capsules[capsule].x0, capsules[capsule].y0, capsules[capsule].x1,
                                   capsules[capsule].y1};
        for (unsigned int end = 0u; end < 4u; end += 2u)
        {
            const embed_i64 square = ((embed_i64)ends[end] * ends[end]) + ((embed_i64)ends[end + 1u] * ends[end + 1u]);
            const int further = square > made->reach[bone];
            made->reach[bone] = further ? square : made->reach[bone];
            made->far[bone][0] = further ? ends[end] : made->far[bone][0];
            made->far[bone][1] = further ? ends[end + 1u] : made->far[bone][1];
        }
    }
}

// The points at the origins of the bones under `top`, the root of the drawn bones. A bone near the origin of its parent
// shares the point of its parent. The spring of a joint turns its bone by the bone above it. A bone of a pixel or two
// has no direction that holds
static void live_origins_put(LiveRig *made, const Reddo2dSkeleton *skeleton, unsigned int top)
{
    made->origin[top] = (unsigned char)live_point_put(made, top, 0, 0, REDDO2D_LIVE_NO_POINT);
    for (unsigned int bone = top + 1u; bone < skeleton->count.bones; bone += 1u)
    {
        const Reddo2dBone *const read = &skeleton->bones[bone];
        const unsigned int parent = read->parent;
        if ((parent == REDDO2D_NONE) || (made->origin[parent] == REDDO2D_LIVE_NO_POINT) || (made->below[bone] == 0u))
        {
            continue;
        }
        const double across = read->value[REDDO2D_BONE_X];
        const double down = read->value[REDDO2D_BONE_Y];
        const int shared = ((across * across) + (down * down)) < (LIVE_NEAR * LIVE_NEAR);
        // a point is below 256, which a byte holds
        made->origin[bone] =
            shared ? made->origin[parent] : (unsigned char)live_point_put(made, bone, 0, 0, made->origin[parent]);
    }
}

// The point at the end of each drawn bone. It is the first point of a child bone that has its own, else a point at the
// far end of its capsules. A bone whose capsules all lie at its origin has no end
static void live_tips_put(LiveRig *made, const Reddo2dSkeleton *skeleton)
{
    for (unsigned int bone = 0u; bone < skeleton->count.bones; bone += 1u)
    {
        const unsigned int origin = made->origin[bone];
        const int drawn = (made->reach[bone] != 0) && (origin != REDDO2D_LIVE_NO_POINT);
        unsigned int tip = REDDO2D_LIVE_NO_POINT;
        for (unsigned int child = bone + 1u; drawn && (child < skeleton->count.bones); child += 1u)
        {
            const int own = (skeleton->bones[child].parent == bone) && (made->origin[child] != origin);
            tip = (own && (tip == REDDO2D_LIVE_NO_POINT)) ? made->origin[child] : tip;
        }
        tip = (drawn && (tip == REDDO2D_LIVE_NO_POINT))
                  ? live_point_put(made, bone, made->far[bone][0], made->far[bone][1], origin)
                  : tip;
        // a point is below 256, which a byte holds
        made->tip[bone] = (unsigned char)tip;
    }
}

// The reaches of the rig, one for each `ik` constraint of 1 or 2 bones in the order of the file. The first bone and the
// end of the last bone must have points. The second bone of 2 must have a point of its own at its origin
static void live_reaches_put(LiveRig *made, const Reddo2dSkeleton *skeleton)
{
    Reddo2dLiveRig *const rig = made->rig;
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        const unsigned int bones = constraint->links;
        if ((constraint->kind != REDDO2D_CONSTRAINT_IK) || (bones == 0u) || (bones > 2u) ||
            (rig->reaches == REDDO2D_LIVE_REACHES))
        {
            continue;
        }
        const unsigned int *const links = &skeleton->links[constraint->first_link];
        const unsigned int first = REDDO2D_SKELETON_INDEX(links[0]);
        const unsigned int last = REDDO2D_SKELETON_INDEX(links[bones - 1u]);
        const unsigned int root = made->origin[first];
        const unsigned int joint = (bones == 2u) ? made->origin[last] : REDDO2D_LIVE_NO_POINT;
        const unsigned int end = made->tip[last];
        const int joined = (bones == 1u) || ((joint != REDDO2D_LIVE_NO_POINT) && (joint != root) && (joint != end));
        if ((root == REDDO2D_LIVE_NO_POINT) || (end == REDDO2D_LIVE_NO_POINT) || (end == root) || !joined)
        {
            continue;
        }
        Reddo2dLiveReach *const reach = &rig->reach[rig->reaches];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = reach->bone, .src = constraint->target_name,
                   .bytes = REDDO2D_CHAIN_BYTES);
        // a point is below REDDO2D_LIVE_POINTS or REDDO2D_LIVE_NO_POINT, which a byte holds
        reach->root = (unsigned char)root;
        reach->joint = (unsigned char)joint;
        reach->end = (unsigned char)end;
        // a softness of a skeleton is far inside the 16 bits of a whole part of 16.16
        reach->softness = live_fixed((float)constraint->value[REDDO2D_IK_SOFTNESS]);
        reach->bend = (constraint->value[REDDO2D_IK_BEND_POSITIVE] != 0.0) ? 1 : -1;
        rig->reaches += 1u;
    }
}

// The rig of the ragdoll of the skeleton, and the body of each `slot`. The root of the drawn bones is the last bone in
// the order of the bones that holds each drawn bone below it. A rig past REDDO2D_LIVE_POINTS points, or a parent after
// its child, gives a rig of 0 points
static void live_rig_made(const Bake *bake)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    Reddo2dLive *const live = bake->args->live;
    LiveRig made = {.rig = live->rig};
    *live->rig = (Reddo2dLiveRig){0};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = made.origin, .val = REDDO2D_LIVE_NO_POINT,
               .bytes = EMBED_SIZEOF(made.origin));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = made.tip, .val = REDDO2D_LIVE_NO_POINT, .bytes = EMBED_SIZEOF(made.tip));
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        live_far_kept(&made, bake, at);
    }
    unsigned int drawn = 0u;
    int ordered = 1;
    for (unsigned int bone = skeleton->count.bones; bone > 0u; bone -= 1u)
    {
        const unsigned int at = bone - 1u;
        const unsigned int parent = skeleton->bones[at].parent;
        const unsigned int mark = (made.reach[at] != 0) ? 1u : 0u;
        made.below[at] += mark;
        drawn += mark;
        ordered &= (parent == REDDO2D_NONE) || (parent < at);
        if ((parent != REDDO2D_NONE) && (parent < at))
        {
            made.below[parent] += made.below[at];
        }
    }
    unsigned int top = REDDO2D_NONE;
    for (unsigned int bone = 0u; bone < skeleton->count.bones; bone += 1u)
    {
        top = (made.below[bone] == drawn) ? bone : top;
    }
    const int rigged = (drawn != 0u) && ordered && (top != REDDO2D_NONE);
    if (rigged)
    {
        live_origins_put(&made, skeleton, top);
        live_tips_put(&made, skeleton);
        live_reaches_put(&made, skeleton);
    }
    const int whole = rigged && (made.full == 0u);
    live->rig->points = whole ? live->rig->points : 0u;
    live->rig->reaches = whole ? live->rig->reaches : 0u;
    for (unsigned int slot = 0u; slot < skeleton->count.slots; slot += 1u)
    {
        const unsigned int bone = skeleton->slots[slot].bone;
        live->bodies[slot] = (Reddo2dLiveBody){whole ? made.origin[bone] : REDDO2D_LIVE_NO_POINT,
                                               whole ? made.tip[bone] : REDDO2D_LIVE_NO_POINT};
    }
}

void bake_live_made(Bake *bake)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    Reddo2dLive *const live = bake->args->live;
    unsigned int capsules = 0u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        BakeRegion *const region = &bake->regions[at];
        region->first_capsule = capsules;
        const unsigned int shapes = (region->kind == BAKE_SHAPES) ? attachment->shapes : 0u;
        for (unsigned int shape = 0u; shape < shapes; shape += 1u)
        {
            capsules += live_shape_made(&live->capsules[capsules], &skeleton->shapes[attachment->first_shape + shape],
                                        &region->local);
        }
        region->capsules = capsules - region->first_capsule;
    }
    live_rig_made(bake);
}

// The place of each point of the rig in the frame `frame`, from the root of the frame. Then the length of the link of
// each point to its parent, 0 for the root. The first frame also marks each upright point
static void live_points_posed(const Bake *bake, unsigned int frame)
{
    const Reddo2dLive *const live = bake->args->live;
    Reddo2dLiveRig *const rig = live->rig;
    embed_i32 *const targets = &live->targets[(embed_word)frame * REDDO2D_LIVE_POINTS * 2u];
    embed_i32 *const rests = &live->rests[(embed_word)frame * REDDO2D_LIVE_POINTS];
    float place[REDDO2D_LIVE_POINTS][2];
    for (unsigned int at = 0u; at < rig->points; at += 1u)
    {
        const Reddo2dPoseBone *const bone = &bake->pose.bones[rig->bone[at]];
        const float x = (float)rig->local[at][0] / 65536.0f;
        const float y = (float)rig->local[at][1] / 65536.0f;
        place[at][0] = (bone->a * x) + (bone->b * y) + bone->world_x - bake->pose.x;
        place[at][1] = (bone->c * x) + (bone->d * y) + bone->world_y - bake->pose.y;
        const unsigned int parent = (rig->parent[at] < at) ? rig->parent[at] : at;
        const float across = place[at][0] - place[parent][0];
        const float down = place[at][1] - place[parent][1];
        targets[2u * at] = live_fixed(place[at][0]);
        targets[(2u * at) + 1u] = live_fixed(place[at][1]);
        rests[at] = live_fixed(arith_root_f32((across * across) + (down * down)));
        const int jointed = parent != at;
        const int above = jointed && ((rig->parent[parent] >= parent) || (rig->upright[parent] != 0u));
        const int up = (down < 0.0f) && (-down > arith_abs_f32(across));
        rig->upright[at] = (frame == 0u) ? (unsigned char)(above && up) : rig->upright[at];
    }
}

void bake_live_posed(Bake *bake, unsigned int frame)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    Reddo2dLive *const live = bake->args->live;
    Reddo2dLiveJoint *const joints = &live->joints[(embed_word)frame * live->slots];
    unsigned char *const order = &live->order[(embed_word)frame * live->slots];
    for (unsigned int place = 0u; place < skeleton->count.slots; place += 1u)
    {
        const unsigned int slot = bake->pose.order[place];
        const unsigned int at = bake->pose.slots[slot].attachment;
        const Reddo2dPoseBone *const bone = &bake->pose.bones[skeleton->slots[slot].bone];
        const BakeRegion *const region = (at == REDDO2D_NONE) ? EMBED_NULL : &bake->regions[at];
        Reddo2dLiveJoint *const joint = &joints[slot];
        // the place of a `slot` is below REDDO2D_SLOTS, which a byte holds
        order[place] = (unsigned char)slot;
        joint->first = (region == EMBED_NULL) ? 0u : region->first_capsule;
        joint->count = (region == EMBED_NULL) ? 0u : region->capsules;
        joint->matrix[0] = live_fixed(bone->a);
        joint->matrix[1] = live_fixed(bone->b);
        joint->matrix[2] = live_fixed(bone->c);
        joint->matrix[3] = live_fixed(bone->d);
        joint->matrix[4] = live_fixed(bone->world_x - bake->pose.x);
        joint->matrix[5] = live_fixed(bone->world_y - bake->pose.y);
        joint->pen = live_fixed(arith_root_f32(arith_abs_f32((bone->a * bone->d) - (bone->b * bone->c))));
        joint->light = (region == EMBED_NULL) ? 0u : bake_light(&bake->pose.slots[slot], &skeleton->attachments[at]);
    }
    live_points_posed(bake, frame);
}
