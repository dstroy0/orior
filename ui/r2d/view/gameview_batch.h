// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_batch.h: the selected lamp of the light batches over the frame of the game view, inside the game view alone
// (gameview.c)
#ifndef R2D_GAMEVIEW_BATCH_H
#define R2D_GAMEVIEW_BATCH_H
#include "../../../includes/window/work.h"
#include "../game/game_editor.h"

// The tiles that the selected lamp of `shown` reaches over the frame at `place`, as a grid in the guide color. Then the
// caster edges that shadow its light, each a line in the warning color. No lamp selected draws nothing
void gameview_batch_draw(const WorkCfg *args, Rect place, const R2dGameEditorShown *shown);

#endif
