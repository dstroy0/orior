// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_region.c: the calls of game_region.h, with the steps that only they take
#include "game_region.h"
#include "../../../includes/base/arith/arith.h"
#include "../../../includes/base/system_calls/query_internal.h"
#include "../../../includes/develop/editor/document.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/graphics/compositor/compositor.h"
#include "../../../includes/graphics/compositor/compositor_internal.h"
#include "../../../includes/program/command_line/command_line_base.h"
#include "../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/reddo/reddo2d/answer.h"
#include "../../../includes/reddo/reddo2d/game.h"
#include "../../../includes/reddo/reddo2d/play.h"
#include "../../../includes/reddo/reddo2d/runner.h"
#include "../../../includes/reddo/reddo2d/statement.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "../../../includes/reddo/reddo2d/world.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/text/text.h"
#include "../../../includes/window/image.h"
#include "../../../includes/window/input_event.h"
#include "../console.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"
#include "verba_scribo/verba_scribo.h"

static int region_parted(int one[4][2], int other[4][2], long long x, long long y);

// 1 where a line across the way `x`, `y` parts the four points of `one` from the four points of `other`
static int region_parted(int one[4][2], int other[4][2], long long x, long long y)
{
    long long least[2] = {0LL, 0LL};
    long long most[2] = {0LL, 0LL};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const long long reach[2] = {(one[at][0] * x) + (one[at][1] * y), (other[at][0] * x) + (other[at][1] * y)};
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            least[side] = ((at == 0u) || (reach[side] < least[side])) ? reach[side] : least[side];
            most[side] = ((at == 0u) || (reach[side] > most[side])) ? reach[side] : most[side];
        }
    }
    return (most[0] < least[1]) || (most[1] < least[0]);
}

// 1 where the box of four corners `corner` touches the rectangle `box`. Two shapes with no dent are apart only where a
// line along a side of one of them parts them
int game_region_touches(int corner[4][2], const int box[4])
{
    int square[4][2] = {{box[0], box[1]}, {box[2], box[1]}, {box[2], box[3]}, {box[0], box[3]}};
    int parted = region_parted(corner, square, 1LL, 0LL) || region_parted(corner, square, 0LL, 1LL);
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const long long across = (long long)corner[side + 1u][0] - corner[side][0];
        const long long down = (long long)corner[side + 1u][1] - corner[side][1];
        parted = parted || region_parted(corner, square, -down, across);
    }
    return !parted;
}
