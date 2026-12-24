// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_region.h: the outlines of the selected instances over the Scene, and the rectangle of a drag that selects
// (ui/r2d/game/game_region.h). A selected instance has an outline in the signal color, as its handle has. Each instance
// below it has one in the link color
#ifndef R2D_GAMEVIEW_REGION_H
#define R2D_GAMEVIEW_REGION_H
#include "gameview.h"

// The marks of the instances read for the draw of the frame at `place`. Then the outlines of the marked ones, where the
// option of the Scene is on (ui/r2d/game/game_options.h)
void gameview_outlines_draw(const WorkCfg *args, Rect place);
// the rectangle of the drag over the frame at `place`, where there is one
void gameview_region_draw(const WorkCfg *args, Rect place);

#endif
