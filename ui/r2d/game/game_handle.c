// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_handle.c: the handles of the instances on the frame (game_handle.h). A place of the room goes onto the frame
// through the lens of the editor
#include "game_handle.h"
#include "game_nested.h"
#include "game_place.h"
#include "game_tree.h"

int game_handle_of(const GameHandleCfg *args)
{
    const Reddo2dGame *const game = &args->runner->play.game;
    if (args->index >= game->count.placements)
    {
        return 0;
    }
    const Reddo2dPlacement *const placement = &game->placements[args->index];
    // an instance that the world has no more, or that is not active, keeps a handle that does not show
    Reddo2dTransform frame = {0};
    const GameNestedCfg nested = {.index = args->index, .frame_out = &frame};
    const int lives = game_nested_frame(&nested) && game_nested_active(&nested);
    const Reddo2dObject *const object = &game->objects[placement->object];
    const int x = game_lens_across(&args->lens, frame.x);
    const int y = game_lens_down(&args->lens, frame.y);
    const int lit = object->light[0] != '\0';
    // the light of an instance takes its scale and its turn, as the scene puts it
    GamePlace way;
    long long light[2];
    game_place_of(&(GamePlaceCfg){.frame = &frame, .place_out = &way});
    game_place_out(&(GamePlaceCfg){.place = &way,
                                   .own_x = object->value[REDDO2D_OBJECT_LIGHT_X],
                                   .own_y = object->value[REDDO2D_OBJECT_LIGHT_Y],
                                   .way_out = light});
    *args->handle_out = (R2dGameEditorHandle){
        .x = x,
        .y = y,
        .line = placement->line,
        .light_x = game_lens_across(&args->lens, frame.x + light[0]),
        .light_y = game_lens_down(&args->lens, frame.y + light[1]),
        .lit = lit ? 1u : 0u,
        .hidden = (!lives || EMBED_CALL(r2d_game_tree.unseen, R2dGameTreeCfg, .index = args->index)) ? 1u : 0u,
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
        if ((distance <= least) && (handle.hidden == 0u) &&
            !EMBED_CALL(r2d_game_tree.barred, R2dGameTreeCfg, .index = each.index))
        {
            least = distance;
            nearest = each.index;
        }
    }
    return nearest;
}
