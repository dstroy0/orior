// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_options.h: the View Options of the Scene, as in the Unity editor. They are the light of the Scene, its gizmos,
// and a switch for each kind of gizmo. The kinds go for the gizmos of the Game too. The options change what the editor
// shows, and never the game. The switch of the eyes is part of the Hierarchy (game_tree.h, game_options.c)
#ifndef R2D_GAME_OPTIONS_H
#define R2D_GAME_OPTIONS_H
#include "embed_types.h"

#include "embed_dispatch_layout.h"

typedef struct R2dSceneOptionsCfg R2dSceneOptionsCfg;

// The switches: the light of the Scene, all of its gizmos, and the panel of the kinds
#define R2D_OPTION_LIT 0u
#define R2D_OPTION_GIZMOS 1u
#define R2D_OPTION_OPEN 2u
// Then the kinds of gizmos: the handles of the instances, the places of their lights, and the boxes of the collisions.
// Then the bones of the ragdolls, the limits of their joints, the points of the shapes, and the outlines of the camera.
// Last the outlines of the selection
#define R2D_OPTION_INSTANCES 3u
#define R2D_OPTION_LIGHTS 4u
#define R2D_OPTION_COLLIDERS 5u
#define R2D_OPTION_BONES 6u
#define R2D_OPTION_LIMITS 7u
#define R2D_OPTION_SHAPES 8u
#define R2D_OPTION_CAMERA 9u
#define R2D_OPTION_OUTLINE 10u
#define R2D_OPTIONS 11u

// 1 where the switch `at` is on, else 0
int r2d_scene_options_on(const R2dSceneOptionsCfg *args);
// the switch `at` turned round. The open editor then draws the Scene again (game_editor.c)
void r2d_scene_options_switched(const R2dSceneOptionsCfg *args);

struct R2dSceneOptionsCfg
{
    unsigned int at;
};

typedef struct
{
    int (*on)(const R2dSceneOptionsCfg *args);
    void (*switched)(const R2dSceneOptionsCfg *args);
} R2dSceneOptionsNs;
EMBED_TABLE_LAYOUT(R2dSceneOptionsNs, on, switched);
EMBED_TABLE_STORAGE R2dSceneOptionsNs r2d_scene_options EMBED_UNUSED = {
    .on = r2d_scene_options_on,
    .switched = r2d_scene_options_switched,
};

// the switch `at` turned round, inside the editor alone
void game_options_switched(const R2dSceneOptionsCfg *args);

#endif
