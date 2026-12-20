// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_body.h: the bodies of the physics of the room in the game editor, inside the editor alone (game_editor.h). Each
// instance with a mask gives its box. Each ragdoll at the pose of its instance gives the bone of each point with a
// parent. A joint with a limit then gives its bone at the low end and at the high end of its range. The read keeps them
// in the space of the room, and the frame takes them by its view and its scale (game_body.c)
#ifndef CLI_GAME_BODY_H
#define CLI_GAME_BODY_H
#include "../../../../includes/reddo/reddo2d/world.h"
#include "game_editor.h"

typedef struct GameBodyCfg GameBodyCfg;

// no body kept
void game_body_cleared(const GameBodyCfg *args);
// The bodies of `world` kept, after each ragdoll takes the pose of its instance. A body past the table is not kept
void game_body_read(const GameBodyCfg *args);
// The body `index` into `body_out`, on the frame whose view starts at the view of `world` at the scale `scale`. 1, or 0
// where no such body is kept
int game_body_body(const GameBodyCfg *args);
// the count of the bodies into `shown_out`
void game_body_shown(const GameBodyCfg *args);

struct GameBodyCfg
{
    Reddo2dWorld *world;
    unsigned int scale;
    unsigned int index;
    CliGameEditorBody *body_out;
    CliGameEditorShown *shown_out;
};

#endif
