// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transform.c: the Transform of a child inside its parent (transform.h). Most children have a parent with one size of
// scale, or no turn of their own. Their scales multiply and their turns add, with no rounding of a turn. Each other
// child takes its values from the product of the two matrices, in doubles.
//
// Each cosine and each sine of a double comes from includes/base/arith, which gives the same bits on each host
#include "transform.h"

#include "../../base/arith/arith.h"

// the degrees of a turn of one radian, and a whole turn in degrees
#define TRANSFORM_DEGREES (180.0 / ARITH_PI)
#define TRANSFORM_TURN 360.0

// the greatest value of 32 bits, whose opposite has 32 bits too
#define TRANSFORM_MOST 2147483647LL

// the number `value` in 16.16, to its nearest and inside 32 bits
static embed_i32 transform_fixed(double value)
{
    // the greatest value of 32 bits is exact in a double
    return (embed_i32)arith_round_whole(arith_clamp(value * 65536.0, -(double)TRANSFORM_MOST, (double)TRANSFORM_MOST));
}

// the product of two numbers in 16.16, to its nearest
static embed_i64 transform_product(embed_i64 one, embed_i64 other)
{
    // two numbers of 32 bits have a product inside 63 bits, and the half does not pass 64 bits
    const embed_i64 product = one * other;
    return (product + ((product < 0) ? -32768 : 32768)) / 65536;
}

// the turn `value` in 16.16, less whole turns where it is past 32 bits
static embed_i32 transform_unwound(embed_i64 value)
{
    const int past = (value > TRANSFORM_MOST) || (value < -TRANSFORM_MOST);
    // the rest of whole turns is inside 360 degrees
    return (embed_i32)(past ? (value % REDDO2D_FIXED(360)) : value);
}

// the size of a scale
static embed_i64 transform_size(embed_i32 scale)
{
    return (scale < 0) ? -(embed_i64)scale : (embed_i64)scale;
}

// 1 where `transform` turns each point of a child by one turn: its scales have one size and it has no skew
static int transform_rigid(const Reddo2dTransform *transform)
{
    return (transform_size(transform->xscale) == transform_size(transform->yscale)) && (transform->shear == 0);
}

// -1 where the two scales of `transform` have two signs, as such a parent turns each child the other way, else 1
static embed_i64 transform_side(const Reddo2dTransform *transform)
{
    return ((transform->xscale < 0) != (transform->yscale < 0)) ? -1 : 1;
}

// The matrix of `transform`: the way of a point across is in 0 and 2, and the way of a point down is in 1 and 3
static void transform_matrix(const Reddo2dTransform *transform, double matrix[4])
{
    const double across = (double)transform->xscale / 65536.0;
    const double down = (double)transform->yscale / 65536.0;
    matrix[0] = across * ((double)transform->turn[0] / 65536.0);
    matrix[1] = down * ((double)transform->turn[3] / 65536.0);
    matrix[2] = -across * ((double)transform->turn[1] / 65536.0);
    matrix[3] = down * ((double)transform->turn[2] / 65536.0);
}

// The product of the matrices `one` and `other` into `out`
static void transform_multiplied(const double one[4], const double other[4], double out[4])
{
    out[0] = (one[0] * other[0]) + (one[1] * other[2]);
    out[1] = (one[0] * other[1]) + (one[1] * other[3]);
    out[2] = (one[2] * other[0]) + (one[3] * other[2]);
    out[3] = (one[2] * other[1]) + (one[3] * other[3]);
}

// The scales, the turn and the skew of `matrix` into `out`. Each scale has the sign of its row of `sign`. The
// scales with those signs give the turn
static void transform_split(const double matrix[4], const double sign[2], Reddo2dTransform *out)
{
    const double turn = arith_atan2(-matrix[2] * sign[0], matrix[0] * sign[0]) * TRANSFORM_DEGREES;
    const double rise = arith_atan2(matrix[1] * sign[1], matrix[3] * sign[1]) * TRANSFORM_DEGREES;
    const double apart = rise - turn;
    // the skew of a shape goes from a half turn back to a half turn on
    const double shear = (apart > (TRANSFORM_TURN / 2.0))    ? (apart - TRANSFORM_TURN)
                         : (apart < -(TRANSFORM_TURN / 2.0)) ? (apart + TRANSFORM_TURN)
                                                             : apart;
    out->xscale = transform_fixed(sign[0] * arith_hypot(matrix[0], matrix[2]));
    out->yscale = transform_fixed(sign[1] * arith_hypot(matrix[1], matrix[3]));
    out->angle = transform_fixed(turn);
    out->shear = transform_fixed(shear);
}

void reddo2d_transform_turned(const Reddo2dTransformCfg *args)
{
    Reddo2dTransform *const transform = args->transform;
    const double turn = ((double)transform->angle / 65536.0) / TRANSFORM_DEGREES;
    transform->turn[0] = transform_fixed(arith_cos(turn));
    transform->turn[1] = transform_fixed(arith_sin(turn));
    const double rise = turn + (((double)transform->shear / 65536.0) / TRANSFORM_DEGREES);
    const int skewed = transform->shear != 0;
    transform->turn[2] = skewed ? transform_fixed(arith_cos(rise)) : transform->turn[0];
    transform->turn[3] = skewed ? transform_fixed(arith_sin(rise)) : transform->turn[1];
}

void reddo2d_transform_out(const Reddo2dTransformCfg *args)
{
    const Reddo2dTransform *const parent = args->parent;
    const Reddo2dTransform *const local = args->local;
    Reddo2dTransform out = {0};
    const embed_i64 across = reddo2d_transform_kept(transform_product(local->x, parent->xscale));
    const embed_i64 down = reddo2d_transform_kept(transform_product(local->y, parent->yscale));
    out.x = reddo2d_transform_kept((embed_i64)parent->x + transform_product(across, parent->turn[0]) +
                                   transform_product(down, parent->turn[3]));
    out.y = reddo2d_transform_kept((embed_i64)parent->y + transform_product(down, parent->turn[2]) -
                                   transform_product(across, parent->turn[1]));
    const int plain = (local->angle == 0) && (local->shear == 0);
    if (plain || transform_rigid(parent))
    {
        const embed_i64 side = transform_side(parent);
        out.xscale = reddo2d_transform_kept(transform_product(local->xscale, parent->xscale));
        out.yscale = reddo2d_transform_kept(transform_product(local->yscale, parent->yscale));
        out.angle = transform_unwound((embed_i64)parent->angle + (side * local->angle));
        out.shear = plain ? parent->shear : transform_unwound(side * local->shear);
    }
    else
    {
        double one[4];
        double other[4];
        double product[4];
        Reddo2dTransform turned = *local;
        EMBED_CALL(reddo2d_transform_turned, Reddo2dTransformCfg, .transform = &turned);
        transform_matrix(parent, one);
        transform_matrix(&turned, other);
        transform_multiplied(one, other, product);
        const double sign[2] = {((parent->xscale < 0) != (local->xscale < 0)) ? -1.0 : 1.0,
                                ((parent->yscale < 0) != (local->yscale < 0)) ? -1.0 : 1.0};
        transform_split(product, sign, &out);
    }
    EMBED_CALL(reddo2d_transform_turned, Reddo2dTransformCfg, .transform = &out);
    *args->out = out;
}

int reddo2d_transform_in(const Reddo2dTransformCfg *args)
{
    const Reddo2dTransform *const parent = args->parent;
    const Reddo2dTransform *const world = args->world;
    double way[4];
    transform_matrix(parent, way);
    const double area = (way[0] * way[3]) - (way[1] * way[2]);
    if (!((area > 0.0) || (area < 0.0)))
    {
        return 0;
    }
    const double inverse[4] = {way[3] / area, -way[1] / area, -way[2] / area, way[0] / area};
    const double x = ((double)world->x - (double)parent->x) / 65536.0;
    const double y = ((double)world->y - (double)parent->y) / 65536.0;
    Reddo2dTransform out = {0};
    out.x = transform_fixed((inverse[0] * x) + (inverse[1] * y));
    out.y = transform_fixed((inverse[2] * x) + (inverse[3] * y));
    const int plain = (world->angle == parent->angle) && (world->shear == parent->shear);
    if (plain || transform_rigid(parent))
    {
        const embed_i64 side = transform_side(parent);
        out.xscale = transform_fixed((double)world->xscale / (double)parent->xscale);
        out.yscale = transform_fixed((double)world->yscale / (double)parent->yscale);
        out.angle = transform_unwound(side * ((embed_i64)world->angle - (embed_i64)parent->angle));
        out.shear = plain ? 0 : transform_unwound(side * world->shear);
    }
    else
    {
        double other[4];
        double product[4];
        transform_matrix(world, other);
        transform_multiplied(inverse, other, product);
        const double sign[2] = {((parent->xscale < 0) != (world->xscale < 0)) ? -1.0 : 1.0,
                                ((parent->yscale < 0) != (world->yscale < 0)) ? -1.0 : 1.0};
        transform_split(product, sign, &out);
    }
    EMBED_CALL(reddo2d_transform_turned, Reddo2dTransformCfg, .transform = &out);
    *args->out = out;
    return 1;
}
