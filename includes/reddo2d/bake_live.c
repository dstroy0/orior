// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_live.c: the tables of a live skeleton (live.h). The capsules of each attachment come once, through the place
// of its keys, into the units of its bone. A curve goes into REDDO2D_LIVE_STEPS lines at even steps of its time.
//
// Each frame then keeps the joint of each `slot` of its pose and its draw order. A joint keeps the matrix of its bone
// from the root of the frame, in the units of the skeleton. The scale of the bake does not touch it
#include "../arith/arith.h"
#include "bake_internal.h"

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
}

void bake_live_posed(Bake *bake, unsigned int frame)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    Reddo2dLive *const live = bake->args->live;
    Reddo2dLiveJoint *const joints = &live->joints[(size_t)frame * live->slots];
    unsigned char *const order = &live->order[(size_t)frame * live->slots];
    for (unsigned int place = 0u; place < skeleton->count.slots; place += 1u)
    {
        const unsigned int slot = bake->pose.order[place];
        const unsigned int at = bake->pose.slots[slot].attachment;
        const Reddo2dPoseBone *const bone = &bake->pose.bones[skeleton->slots[slot].bone];
        const BakeRegion *const region = (at == REDDO2D_NONE) ? NULL : &bake->regions[at];
        Reddo2dLiveJoint *const joint = &joints[slot];
        // the place of a `slot` is below REDDO2D_SLOTS, which a byte holds
        order[place] = (unsigned char)slot;
        joint->first = (region == NULL) ? 0u : region->first_capsule;
        joint->count = (region == NULL) ? 0u : region->capsules;
        joint->matrix[0] = live_fixed(bone->a);
        joint->matrix[1] = live_fixed(bone->b);
        joint->matrix[2] = live_fixed(bone->c);
        joint->matrix[3] = live_fixed(bone->d);
        joint->matrix[4] = live_fixed(bone->world_x - bake->pose.x);
        joint->matrix[5] = live_fixed(bone->world_y - bake->pose.y);
        joint->pen = live_fixed(arith_root_f32(arith_abs_f32((bone->a * bone->d) - (bone->b * bone->c))));
        joint->light = (region == NULL) ? 0u : bake_light(&bake->pose.slots[slot], &skeleton->attachments[at]);
    }
}
