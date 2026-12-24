// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// box_select_test.c: the check of a box select. A drag in each direction gives one box. The box selects the places
// inside it, and the polygons and paths that it touches or covers
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/box_select.h"
#include "../../../ui/cli/cli_check.h"

// a square from 0 to 10 on each axis
static const float s_square[] = {0.0f, 0.0f, 10.0f, 0.0f, 10.0f, 10.0f, 0.0f, 10.0f};
// two knots at 0, 0 and 30, 0, whose handles pull the curve down to 15, 15
static const float s_path[] = {-10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 20.0f, 30.0f, 20.0f, 30.0f, 0.0f, 40.0f, 0.0f};

// 1 where the square meets the box from `left`, `top` to `right`, `bottom`
static int square_met(float left, float top, float right, float bottom)
{
    return EMBED_CALL(reddo2d_box_select.polygon, Reddo2dBoxSelectCfg, .box = {left, top, right, bottom},
                      .places_read = s_square, .count = 4u);
}

// 1 where the path meets the box from `left`, `top` to `right`, `bottom`
static int path_met(float left, float top, float right, float bottom, unsigned int closed)
{
    return EMBED_CALL(reddo2d_box_select.path, Reddo2dBoxSelectCfg, .box = {left, top, right, bottom},
                      .places_read = s_path, .count = 6u, .closed = closed);
}

static void drag_checked(void)
{
    const Reddo2dSelectBox box =
        EMBED_CALL(reddo2d_box_select.dragged, Reddo2dBoxSelectCfg, .from = {8.0f, -2.0f}, .to = {3.0f, 5.0f});
    cli_check((box.left == 3.0f) && (box.top == -2.0f) && (box.right == 8.0f) && (box.bottom == 5.0f),
              "a drag to the left gives the box of a drag to the right");
    unsigned long long picks[1] = {1ULL << 40u};
    EMBED_CALL(reddo2d_box_select.picked, Reddo2dBoxSelectCfg, .box = {5.0f, 0.0f, 12.0f, 10.0f},
               .places_read = s_square, .count = 4u, .picks_out = picks);
    cli_check(picks[0] == ((1ULL << 40u) | 6ULL), "a box selects the places inside it and keeps each other bit");
}

static void polygon_checked(void)
{
    cli_check(square_met(-5.0f, 4.0f, 2.0f, 6.0f), "a box over a side touches the polygon");
    cli_check(square_met(4.0f, 4.0f, 6.0f, 6.0f), "a box inside a polygon selects it");
    cli_check(square_met(-5.0f, -5.0f, 15.0f, 15.0f), "a box round a polygon selects it");
    cli_check(!square_met(11.0f, 0.0f, 15.0f, 10.0f), "a box beside a polygon does not select it");
    const int inside = EMBED_CALL(reddo2d_box_select.inside, Reddo2dBoxSelectCfg, .places_read = s_square, .count = 4u,
                                  .from = {5.0f, 5.0f});
    const int outside = EMBED_CALL(reddo2d_box_select.inside, Reddo2dBoxSelectCfg, .places_read = s_square, .count = 4u,
                                   .from = {12.0f, 5.0f});
    cli_check(inside && !outside, "a place in the middle is inside, and a place at the right is not");
}

static void path_checked(void)
{
    cli_check(path_met(14.0f, 14.0f, 16.0f, 16.0f, 0u), "a box on the curve selects the path");
    cli_check(!path_met(14.0f, 17.0f, 16.0f, 21.0f, 0u), "a box between the handles, off the curve, does not");
    cli_check(!path_met(14.0f, -12.0f, 16.0f, 2.0f, 0u) && path_met(14.0f, -12.0f, 16.0f, 2.0f, 1u),
              "the curve from the last knot to the first is there on a closed path alone");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    drag_checked();
    polygon_checked();
    path_checked();
    return cli_on_check();
}
