// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_body.h: the bodies of the physics of the room in the game editor, inside the editor alone (game_editor.h). Each
// instance with a mask gives its box. Each ragdoll at the pose of its instance gives the bone of each point with a
// parent. A joint with a limit then gives its bone at the low end and at the high end of its range. The read keeps them
// in the space of the room, and the frame takes them through its lens (game_body.c)
#ifndef R2D_GAME_BODY_H
#define R2D_GAME_BODY_H
#include "../../../includes/reddo/reddo2d/world.h"
#include "game_editor.h"
#include "game_lens.h"

typedef struct GameBodyCfg GameBodyCfg;

// no body kept
void game_body_cleared(const GameBodyCfg *args);
// The bodies of `world` kept, after each ragdoll takes the pose of its instance. A body past the table is not kept.
//
// Where `live` is 1, the world plays, and each ragdoll keeps its pose. The frame shows the share `share` of the way
// from the last step to the next, and each body goes there
void game_body_read(const GameBodyCfg *args);
// The body `index` into `body_out`, on the frame through the lens `lens`. 1, or 0 where no such body is kept
int game_body_body(const GameBodyCfg *args);
// the count of the bodies into `shown_out`
void game_body_shown(const GameBodyCfg *args);

struct GameBodyCfg
{
    Reddo2dWorld *world;
    int live;
    embed_i32 share;
    GameLens lens;
    unsigned int index;
    R2dGameEditorBody *body_out;
    R2dGameEditorShown *shown_out;
};

#endif
