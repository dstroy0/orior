// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_handle.c: the handles of the instances on the frame (game_handle.h). A place of the room goes onto the frame
// through the lens of the editor
#include "game_handle.h"
#include "../../../includes/editor/view.h"
#include "game_place.h"
#include "game_shape.h"
#include "game_tree.h"

// The drag: whether a press holds a handle, and whether the drag wrote its place. Then the place of the press on the
// frame, and the place of the instance in the room at the press
typedef struct
{
    unsigned int held;
    unsigned int written;
    int pressed_x;
    int pressed_y;
    embed_i32 start_x;
    embed_i32 start_y;
} GameHandleDrag;

static GameHandleDrag s_drag;

int game_handle_of(const GameHandleCfg *args)
{
    const Reddo2dGame *const game = &args->runner->play.game;
    if (args->index >= game->count.placements)
    {
        return 0;
    }
    const Reddo2dPlacement *const placement = &game->placements[args->index];
    const Reddo2dObject *const object = &game->objects[placement->object];
    const int x = game_lens_across(&args->lens, placement->x);
    const int y = game_lens_down(&args->lens, placement->y);
    const int lit = object->light[0] != '\0';
    // the light of an instance takes its scale and its turn, as the scene puts it
    GamePlace way;
    long long light[2];
    game_place_of(&(GamePlaceCfg){.object = object, .place_out = &way});
    game_place_out(&(GamePlaceCfg){.place = &way,
                                   .own_x = object->value[REDDO2D_OBJECT_LIGHT_X],
                                   .own_y = object->value[REDDO2D_OBJECT_LIGHT_Y],
                                   .way_out = light});
    *args->handle_out = (R2dGameEditorHandle){
        .x = x,
        .y = y,
        .line = placement->line,
        .light_x = game_lens_across(&args->lens, placement->x + light[0]),
        .light_y = game_lens_down(&args->lens, placement->y + light[1]),
        .lit = lit ? 1u : 0u,
    };
    return 1;
}

unsigned int game_handle_nearest(const GameHandleCfg *args)
{
    unsigned int nearest = R2D_GAME_EDITOR_NONE;
    long long least = (long long)R2D_GAME_EDITOR_GRIP * R2D_GAME_EDITOR_GRIP;
    R2dGameEditorHandle handle;
    GameHandleCfg each = *args;
    each.handle_out = &handle;
    for (each.index = 0u; game_handle_of(&each) != 0; each.index += 1u)
    {
        const long long across = (long long)handle.x - args->x;
        const long long down = (long long)handle.y - args->y;
        const long long distance = (across * across) + (down * down);
        if ((distance <= least) && !EMBED_CALL(r2d_game_tree.barred, R2dGameTreeCfg, .index = each.index))
        {
            least = distance;
            nearest = each.index;
        }
    }
    return nearest;
}

void game_handle_taken(const GameHandleCfg *args)
{
    const Reddo2dPlacement *const placement = &args->runner->play.game.placements[args->index];
    s_drag = (GameHandleDrag){
        .held = 1u, .pressed_x = args->x, .pressed_y = args->y, .start_x = placement->x, .start_y = placement->y};
}

int game_handle_moved(const GameHandleCfg *args)
{
    if (s_drag.held == 0u)
    {
        return 0;
    }
    const Reddo2dPlacement *const placement = &args->runner->play.game.placements[args->index];
    const int taken = game_shape_placed(&(GameShapeCfg){
        .key = args->key,
        .lens = args->lens,
        .x = args->x - s_drag.pressed_x,
        .y = args->y - s_drag.pressed_y,
        .at = placement->at,
        .line = placement->line,
        .place_x = (long long)s_drag.start_x >> REDDO2D_FIXED_SHIFT,
        .place_y = (long long)s_drag.start_y >> REDDO2D_FIXED_SHIFT,
        .drag = (s_drag.written != 0u) ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN,
    });
    s_drag.written = (taken || (s_drag.written != 0u)) ? 1u : 0u;
    return taken;
}

void game_handle_released(const GameHandleCfg *args)
{
    (void)args;
    s_drag = (GameHandleDrag){.held = 0u};
}
