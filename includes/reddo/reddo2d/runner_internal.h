// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner_internal.h: what the sources of the runner share. That is the draw of a view whose size a rule changes, and
// the cells and the surface of the view (runner.c, runner_zoom.c)
#ifndef REDDO2D_RUNNER_INTERNAL_H
#define REDDO2D_RUNNER_INTERNAL_H
#include "runner.h"

// One axis of a draw of a view. First come the whole pixels of the room past each side of the view, and the pixels of
// the drawn view with them. Then the place of the picture in that drawn view: its start and its length,
// in 16.16 of its pixels
typedef struct
{
    unsigned int margin;
    embed_i64 pixels;
    embed_i64 from;
    embed_i64 length;
} RunAxis;

// A draw of a view: its size in 16.16 and its two axes. `zoomed` is 1 where that size is not the one of the game
typedef struct
{
    embed_i32 width;
    embed_i32 height;
    RunAxis across;
    RunAxis down;
    int zoomed;
} RunZoom;

// The limits of a compositor for a view of `width` by `height` pixels at most in `runner`
CompositorLimitsCfg runner_limits(const Reddo2dRunner *runner, unsigned int width, unsigned int height);
// the cell of the view of `runner` with its picture, and the cell of its compositor given back
void runner_view_given(Reddo2dRunner *runner);
// The surface of the view opened on the compositor of `runner` at `width` by `height` pixels, with nothing on its
// layers. 1, or 0 for a size that the compositor refuses
int runner_surface_opened(Reddo2dRunner *runner, unsigned int width, unsigned int height);
// the number at the share `alpha` of the way from `before` a step to `after` it, each in 16.16
embed_i64 runner_between(embed_i32 before, embed_i32 after, embed_i32 alpha);
// the draw of the view of the world at the share `alpha` of the way between its two steps
RunZoom runner_zoomed(const Reddo2dRunner *runner, embed_i32 alpha);
// The texts of the game of `runner` baked into its compositor. Where the pool has no cell for them, they stay open
void runner_texts_baked(Reddo2dRunner *runner);
// the drawn view of `runner` at the size of the draw `zoom`, or at the part of it that its cells hold. 1 for a new
// size, else 0
int runner_view_resized(Reddo2dRunner *runner, const RunZoom *zoom);
// The box `made` of the drawn view put into the picture of `runner`, or the whole picture where `whole` is 1. The
// answer is the box in the picture
CompositorRect runner_pictured(Reddo2dRunner *runner, const RunZoom *zoom, CompositorRect made, int whole);
// the box `texts` of the window marked dirty in the drawn view of `runner`. The view of the game is at `left`, `top`
// of the window
void runner_texts_damaged(Reddo2dRunner *runner, const RunZoom *zoom, CompositorRect texts, embed_i32 left,
                          embed_i32 top);

#endif
