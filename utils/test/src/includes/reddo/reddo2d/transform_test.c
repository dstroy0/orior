// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// transform_test.c: the check of the Transform of a child inside its parent. The world place, scales and turn of a
// child come from those of its parent. A parent that faces the other way turns its child round. A parent with two
// sizes of scale skews a child that has a turn.
//
// The way back gives the local values again. A parent with no area has no way back. The ways of a skewed child are
// those of the product of the two matrices
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/transform.h"
#include "../../../ui/cli/cli_check.h"

// a number of the check in 16.16
#define CHECK_VALUE(number) ((embed_i32)((number) * 65536.0))
// the most difference of two values that are not exact, in parts of 65536, and that of two turns
#define CHECK_NEAR 4
#define CHECK_TURN_NEAR 66

// a Transform with the values of the check, in 16.16
static Reddo2dTransform transform_of(double x, double y, double xscale, double yscale, double angle)
{
    Reddo2dTransform transform = {.x = CHECK_VALUE(x),
                                  .y = CHECK_VALUE(y),
                                  .xscale = CHECK_VALUE(xscale),
                                  .yscale = CHECK_VALUE(yscale),
                                  .angle = CHECK_VALUE(angle)};
    EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &transform);
    return transform;
}

// whether two values differ by `most` at most
static int near(embed_i32 one, embed_i32 other, embed_i64 most)
{
    const embed_i64 apart = (embed_i64)one - (embed_i64)other;
    return (apart <= most) && (apart >= -most);
}

// whether the two Transforms have places and scales inside `most` of each other, and turns inside `turn`
static int alike(const Reddo2dTransform *one, const Reddo2dTransform *other, embed_i64 most, embed_i64 turn)
{
    return near(one->x, other->x, most) && near(one->y, other->y, most) && near(one->xscale, other->xscale, most) &&
           near(one->yscale, other->yscale, most) && near(one->angle, other->angle, turn) &&
           near(one->shear, other->shear, turn);
}

// a row of the check: the parent, the local Transform of the child, and its world Transform
typedef struct
{
    const char *name;
    double parent[5];
    double local[5];
    double world[5];
} CheckRow;

// each row is exact both ways
static const CheckRow s_rows[] = {
    {"a parent with no turn adds its place alone", {100, 50, 1, 1, 0}, {10, 20, 2, 3, 30}, {110, 70, 2, 3, 30}},
    {"a quarter turn takes the way across up", {100, 50, 1, 1, 90}, {10, 0, 1, 1, 0}, {100, 40, 1, 1, 90}},
    {"a quarter turn takes the way down to the right", {100, 50, 1, 1, 90}, {0, 10, 1, 1, 0}, {110, 50, 1, 1, 90}},
    {"a parent that faces left turns its child round", {100, 50, -1, 1, 0}, {10, 0, 1, 1, 30}, {90, 50, -1, 1, -30}},
    {"a parent upside down turns its child over", {100, 50, 1, -1, 0}, {0, 10, 1, 1, 30}, {100, 40, 1, -1, -30}},
    {"a parent that faces left with a turn", {100, 50, -1, 1, 90}, {10, 0, 1, 1, 30}, {100, 60, -1, 1, 60}},
    {"two sizes of scale with no turn of the child", {100, 50, 2, 1, 0}, {10, 10, 3, 5, 0}, {120, 60, 6, 5, 0}},
    {"two sizes of scale and a turn of the parent", {100, 50, 2, 1, 90}, {10, 10, 3, 5, 0}, {110, 30, 6, 5, 90}},
};

static void rows_checked(void)
{
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_rows) / EMBED_SIZEOF(s_rows[0])); at += 1u)
    {
        const CheckRow *const row = &s_rows[at];
        const double *const of_parent = row->parent;
        const double *const of_local = row->local;
        const double *const of_world = row->world;
        const Reddo2dTransform parent =
            transform_of(of_parent[0], of_parent[1], of_parent[2], of_parent[3], of_parent[4]);
        const Reddo2dTransform local = transform_of(of_local[0], of_local[1], of_local[2], of_local[3], of_local[4]);
        const Reddo2dTransform world = transform_of(of_world[0], of_world[1], of_world[2], of_world[3], of_world[4]);
        Reddo2dTransform out = {0};
        EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &parent, .local = &local, .out = &out);
        cli_check(alike(&out, &world, 0, 0), row->name);
        Reddo2dTransform back = {0};
        cli_check(
            EMBED_CALL(reddo2d_transform.in, Reddo2dTransformCfg, .parent = &parent, .world = &out, .out = &back) &&
                alike(&back, &local, 0, 0),
            "the way back gives the local values");
    }
}

// The world place in 16.16 of the point `x`, `y` of a Transform of the check, by the rule of transform.h
static void point_of(const Reddo2dTransform *transform, double x, double y, double *out)
{
    const double across = (x * (double)transform->xscale) / 65536.0;
    const double down = (y * (double)transform->yscale) / 65536.0;
    out[0] = (double)transform->x + (across * transform->turn[0]) + (down * transform->turn[3]);
    out[1] = (double)transform->y + (down * transform->turn[2]) - (across * transform->turn[1]);
}

// A child with a turn in a parent with two sizes of scale. A point of the child goes to one place through its world
// Transform. It goes to the same place through its local one and then the parent. The numbers of the first row come
// from the matrix 2 0 0 1 times a turn of 45 degrees
static void skews_checked(void)
{
    const Reddo2dTransform wide = transform_of(0.0, 0.0, 2.0, 1.0, 0.0);
    const Reddo2dTransform turned = transform_of(0.0, 0.0, 1.0, 1.0, 45.0);
    Reddo2dTransform out = {0};
    EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &wide, .local = &turned, .out = &out);
    cli_check(near(out.xscale, CHECK_VALUE(1.5811388), CHECK_NEAR) &&
                  near(out.yscale, CHECK_VALUE(1.5811388), CHECK_NEAR) &&
                  near(out.angle, CHECK_VALUE(26.5650512), CHECK_TURN_NEAR) &&
                  near(out.shear, CHECK_VALUE(36.8698976), CHECK_TURN_NEAR),
              "a turn in a parent of two sizes of scale has a skew");
    static const double parents[4][5] = {
        {30, 40, 2, 1, 20}, {30, 40, -2, 0.5, -70}, {-5, 8, 1.5, -3, 200}, {30, 40, -0.75, -2, 33}};
    static const double locals[3][5] = {{12, -7, 1, 1, 45}, {3, 9, -1.25, 2, 110}, {-20, 4, 0.5, -1, -15}};
    unsigned int right = 0u;
    unsigned int back_right = 0u;
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        const double *const one = parents[at / 3u];
        const double *const two = locals[at % 3u];
        const Reddo2dTransform parent = transform_of(one[0], one[1], one[2], one[3], one[4]);
        const Reddo2dTransform local = transform_of(two[0], two[1], two[2], two[3], two[4]);
        EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &parent, .local = &local, .out = &out);
        double inner[2] = {0.0, 0.0};
        double through[2] = {0.0, 0.0};
        double direct[2] = {0.0, 0.0};
        point_of(&local, 16.0, -24.0, inner);
        point_of(&parent, inner[0] / 65536.0, inner[1] / 65536.0, through);
        point_of(&out, 16.0, -24.0, direct);
        // a hundredth of a pixel, over a way of about 100 pixels with cosines of 16 bits
        right += ((arith_abs(through[0] - direct[0]) < 655.0) && (arith_abs(through[1] - direct[1]) < 655.0)) ? 1u : 0u;
        Reddo2dTransform back = {0};
        const int gave =
            EMBED_CALL(reddo2d_transform.in, Reddo2dTransformCfg, .parent = &parent, .world = &out, .out = &back);
        back_right += (gave && alike(&back, &local, 16, 8 * CHECK_TURN_NEAR)) ? 1u : 0u;
    }
    cli_check(right == 12u, "a point of a skewed child is where the two matrices put it");
    cli_check(back_right == 12u, "the way back of a skewed child gives its local values");
}

// a Transform of the check with the skew `shear` too
static Reddo2dTransform sheared_of(const double value[6])
{
    Reddo2dTransform transform = transform_of(value[0], value[1], value[2], value[3], value[4]);
    transform.shear = CHECK_VALUE(value[5]);
    EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &transform);
    return transform;
}

// Parents that have a skew, as the child of a skewed child has. The child of the first pair passes a half turn with its
// way across alone. That of the second pair passes it the other way
static void sheared_checked(void)
{
    static const double pairs[5][2][6] = {{{30, 40, 1, 1, 0, 36.869898}, {12, -7, 1, 1, 160, 0}},
                                          {{30, 40, 1, 1, 0, -36.869898}, {12, -7, 1, 1, -160, 0}},
                                          {{30, 40, 2, 1, 20, 25}, {12, 9, 1.5, 0.5, 45, 0}},
                                          {{30, 40, -1.5, 1.5, 70, -40}, {-3, 9, 1, 2, 30, 10}},
                                          {{-5, 8, 1, 1, 10, 30}, {0, 20, 1, 1, 90, -15}}};
    unsigned int right = 0u;
    unsigned int back_right = 0u;
    unsigned int inside = 0u;
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        const Reddo2dTransform parent = sheared_of(pairs[at][0]);
        const Reddo2dTransform local = sheared_of(pairs[at][1]);
        Reddo2dTransform out = {0};
        EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &parent, .local = &local, .out = &out);
        double inner[2] = {0.0, 0.0};
        double through[2] = {0.0, 0.0};
        double direct[2] = {0.0, 0.0};
        point_of(&local, 16.0, -24.0, inner);
        point_of(&parent, inner[0] / 65536.0, inner[1] / 65536.0, through);
        point_of(&out, 16.0, -24.0, direct);
        right += ((arith_abs(through[0] - direct[0]) < 655.0) && (arith_abs(through[1] - direct[1]) < 655.0)) ? 1u : 0u;
        inside += ((out.shear <= CHECK_VALUE(180.0)) && (out.shear >= CHECK_VALUE(-180.0))) ? 1u : 0u;
        Reddo2dTransform back = {0};
        const int gave =
            EMBED_CALL(reddo2d_transform.in, Reddo2dTransformCfg, .parent = &parent, .world = &out, .out = &back);
        back_right += (gave && alike(&back, &local, 16, 8 * CHECK_TURN_NEAR)) ? 1u : 0u;
    }
    cli_check(right == 5u, "a point of a child of a skewed parent is where the two matrices put it");
    cli_check(inside == 5u, "a skew is between a half turn back and a half turn on");
    cli_check(back_right == 5u, "the way back out of a skewed parent gives the local values");
}

// A child with no turn takes the turn and the skew of its parent whole, and its scales multiply. A matrix in doubles
// gives a turn that differs by some parts of 65536
static void plain_checked(void)
{
    static const double parents[3][6] = {{0, 0, 2, 1, 30, 25}, {0, 0, 0.5, 3, 123.4, -40}, {0, 0, 1, 1, 17.7, 12.3}};
    unsigned int exact = 0u;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        const Reddo2dTransform parent = sheared_of(parents[at]);
        const Reddo2dTransform local = transform_of(0.0, 0.0, 3.0, 5.0, 0.0);
        const Reddo2dTransform world = sheared_of(
            (const double[6]){0.0, 0.0, parents[at][2] * 3.0, parents[at][3] * 5.0, parents[at][4], parents[at][5]});
        Reddo2dTransform out = {0};
        EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &parent, .local = &local, .out = &out);
        Reddo2dTransform back = {0};
        const int gave =
            EMBED_CALL(reddo2d_transform.in, Reddo2dTransformCfg, .parent = &parent, .world = &out, .out = &back);
        exact += (gave && alike(&out, &world, 0, 0) && alike(&back, &local, 0, 0)) ? 1u : 0u;
    }
    cli_check(exact == 3u, "a child with no turn has the turn and the skew of its parent, each exact");
    // the world turn is that of the parent and its skew is not, thus the child has a skew of its own
    const Reddo2dTransform wide = transform_of(0.0, 0.0, 2.0, 1.0, 0.0);
    const Reddo2dTransform world = sheared_of((const double[6]){0.0, 0.0, 1.0, 1.0, 0.0, 30.0});
    Reddo2dTransform local = {0};
    Reddo2dTransform out = {0};
    const int gave =
        EMBED_CALL(reddo2d_transform.in, Reddo2dTransformCfg, .parent = &wide, .world = &world, .out = &local);
    EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &wide, .local = &local, .out = &out);
    cli_check(gave && (local.shear > CHECK_VALUE(16.0)) && (local.shear < CHECK_VALUE(16.2)) &&
                  alike(&out, &world, CHECK_NEAR, CHECK_TURN_NEAR),
              "a skew that differs from that of the parent stays with the child");
    const Reddo2dTransform less = transform_of(0.0, 0.0, 0.75, 0.75, 0.0);
    const Reddo2dTransform least = {.x = 1, .y = -1, .xscale = 1, .yscale = -1};
    EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &less, .local = &least, .out = &out);
    cli_check((out.x == 1) && (out.y == -1) && (out.xscale == 1) && (out.yscale == -1),
              "a product goes to its nearest part of 65536");
}

static void bounds_checked(void)
{
    const Reddo2dTransform flat = transform_of(100.0, 50.0, 0.0, 1.0, 0.0);
    const Reddo2dTransform local = transform_of(10.0, 10.0, 1.0, 1.0, 0.0);
    Reddo2dTransform out = {0};
    EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &flat, .local = &local, .out = &out);
    cli_check((out.x == CHECK_VALUE(100.0)) && (out.y == CHECK_VALUE(60.0)) && (out.xscale == 0) &&
                  (out.yscale == CHECK_VALUE(1.0)),
              "a parent with a scale of 0 puts its child on a line");
    Reddo2dTransform kept = local;
    cli_check(
        (EMBED_CALL(reddo2d_transform.in, Reddo2dTransformCfg, .parent = &flat, .world = &out, .out = &kept) == 0) &&
            alike(&kept, &local, 0, 0),
        "a parent with no area has no way back, and the local values stay");
    const Reddo2dTransform far_parent = transform_of(32767.0, -32768.0, 100.0, 100.0, 32700.0);
    const Reddo2dTransform far_local = transform_of(32767.0, 32767.0, 1000.0, -1000.0, 32700.0);
    EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &far_parent, .local = &far_local, .out = &out);
    cli_check((out.xscale == 2147483647) && (out.yscale == -2147483647), "a scale past 32 bits stops at the greatest");
    // 65400 degrees are 181 whole turns and 240 degrees
    cli_check(out.angle == CHECK_VALUE(240.0), "a turn past 32 bits loses whole turns");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    rows_checked();
    skews_checked();
    sheared_checked();
    plain_checked();
    bounds_checked();
    return cli_on_check();
}
