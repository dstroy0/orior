// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_body.c: the calls of game_body.h, with the steps that only they take
#include "game_body.h"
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

// the place at the share `share` of the way from `before` to `after`
embed_i32 game_body_between(embed_i32 before, embed_i32 after, embed_i32 share)
{
    // the share is below 65536, and thus the place lies between two numbers of 32 bits
    return before + (embed_i32)((((embed_i64)after - before) * share) / REDDO2D_FIXED(1));
}

unsigned int game_body_ragdoll(const Reddo2dWorld *world, unsigned int row, embed_i32 share, const embed_i32 *spans,
                               GameBody *bones_out)
{
    const PhysicsRagdoll *const ragdoll = &world->ragdolls[world->ragdoll[row]];
    const unsigned int placement = world->placement[row];
    unsigned int kept = 0u;
    const unsigned int count = (ragdoll->count < PHYSICS_POINTS) ? ragdoll->count : PHYSICS_POINTS;
    for (unsigned int point = 0u; point < count; point += 1u)
    {
        const unsigned int parent = ragdoll->parent[point];
        if (parent >= point)
        {
            continue;
        }
        const embed_i32 joint_x = game_body_between(ragdoll->x_previous[parent], ragdoll->x[parent], share);
        const embed_i32 joint_y = game_body_between(ragdoll->y_previous[parent], ragdoll->y[parent], share);
        const embed_i32 end_x = game_body_between(ragdoll->x_previous[point], ragdoll->x[point], share);
        const embed_i32 end_y = game_body_between(ragdoll->y_previous[point], ragdoll->y[point], share);
        bones_out[kept] = (GameBody){joint_x, joint_y, end_x, end_y, R2D_GAME_EDITOR_BONE, placement};
        kept += 1u;
        if (((ragdoll->limited >> point) & 1u) != 0u)
        {
            // the limits go with their joint, whose way in one step fits 32 bits
            const embed_i32 *const span = &spans[4u * point];
            const embed_i32 x = joint_x - ragdoll->x[parent];
            const embed_i32 y = joint_y - ragdoll->y[parent];
            bones_out[kept] = (GameBody){joint_x, joint_y, span[0] + x, span[1] + y, R2D_GAME_EDITOR_LIMIT, placement};
            bones_out[kept + 1u] =
                (GameBody){joint_x, joint_y, span[2] + x, span[3] + y, R2D_GAME_EDITOR_LIMIT, placement};
            kept += 2u;
        }
    }
    return kept;
}
