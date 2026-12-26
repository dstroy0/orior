// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_body.h: the bodies of the physics of the room in the game editor, inside the editor alone (game_editor.h). Each
// instance with a mask gives its box. Each ragdoll at the pose of its instance gives the bone of each point with a
// parent. A joint with a limit then gives its bone at the low end and at the high end of its range. The read keeps them
// in the space of the room, and the frame takes them through its lens (game_body.c). Each call here keeps no state, and
// the state machine is in game_editor.c.
#ifndef R2D_GAME_BODY_H
#define R2D_GAME_BODY_H
#include "game_editor.h"

// The bodies of the physics of the room in the game editor, inside the editor alone (game_editor.h). Each
// instance with a mask gives its box. Each ragdoll at the pose of its instance gives the bone of each point with a
// parent. A joint with a limit then gives its bone at the low end and at the high end of its range. The read keeps them
// in the space of the room, and the frame takes them through its lens (game_editor.c)

typedef struct GameBodyCfg GameBodyCfg;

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

// the most bodies: a box for each instance, then a bone and two limits for each point of each ragdoll
#define GAME_BODY_MOST (REDDO2D_INSTANCES + (REDDO2D_RAGDOLLS * PHYSICS_POINTS * 3u))

// the most bodies of one ragdoll: a bone and two limits for each point
#define GAME_BODY_RAGDOLL_MOST (PHYSICS_POINTS * 3u)

// A body in 16.16 of the room: its two ends or its corners, and its kind, a R2D_GAME_EDITOR_* kind. Then the placement
// of its instance
typedef struct
{
    embed_i32 x0;
    embed_i32 y0;
    embed_i32 x1;
    embed_i32 y1;
    unsigned int kind;
    unsigned int placement;
} GameBody;

// the place at the share `share` of the way from `before` to `after`
embed_i32 game_body_between(embed_i32 before, embed_i32 after, embed_i32 share);

// The bones and the limits of the ragdoll of the row `row` of `world` put into `bones_out`, at the share `share` of its
// step. `spans` holds the four ends of the limits of each point, as physics_ragdoll.spanned gives them. The row has a
// ragdoll with a pose. `bones_out` holds GAME_BODY_RAGDOLL_MOST bodies. The count of bodies is the answer
unsigned int game_body_ragdoll(const Reddo2dWorld *world, unsigned int row, embed_i32 share, const embed_i32 *spans,
                               GameBody *bones_out);

#endif
