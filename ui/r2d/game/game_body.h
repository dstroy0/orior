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

// the place at the share `share` of the way from `before` to `after`
embed_i32 game_body_between(embed_i32 before, embed_i32 after, embed_i32 share);

#endif
