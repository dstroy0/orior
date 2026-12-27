// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_zoom.c: the steps of the zoom of the Scene and the frame of a zoom (game_zoom.h). Each call reads its values
// from its arguments alone
#include "game_zoom.h"

// half of the side that a row with no box takes in a frame of the selection, in 16.16
#define ZOOM_POINT ((long long)REDDO2D_FIXED(16))

// the shares of a zoom below 1, the largest share first
static const int s_shares[] = {GAME_ZOOM_FARTHEST, 6, 4, 3, 2};
#define ZOOM_SHARES ((unsigned int)(EMBED_SIZEOF(s_shares) / EMBED_SIZEOF(s_shares[0])))

// the zoom above the whole zoom `zoom`: one more, or a quarter more where that is more
static int zoom_above(int zoom)
{
    const int quarter = zoom / 4;
    return zoom + ((quarter > 1) ? quarter : 1);
}

int game_zoom_nearer(const GameZoomCfg *args)
{
    if (args->zoom >= 1)
    {
        const int above = zoom_above(args->zoom);
        return (above > args->nearest) ? args->nearest : above;
    }
    for (unsigned int at = 0u; at < ZOOM_SHARES; at += 1u)
    {
        if (s_shares[at] < -args->zoom)
        {
            return -s_shares[at];
        }
    }
    return 1;
}

int game_zoom_farther(const GameZoomCfg *args)
{
    if (args->zoom > 1)
    {
        int below = 1;
        while (zoom_above(below) < args->zoom)
        {
            below = zoom_above(below);
        }
        return below;
    }
    const int share = (args->zoom < 0) ? -args->zoom : 1;
    for (unsigned int at = ZOOM_SHARES; at > 0u; at -= 1u)
    {
        if ((s_shares[at - 1u] > share) && (s_shares[at - 1u] <= args->farthest))
        {
            return -s_shares[at - 1u];
        }
    }
    return args->zoom;
}

GameLens game_zoom_lens(const GameZoomCfg *args)
{
    // a zoom is a small number, and a share has no sign
    return (GameLens){.scale = (args->zoom > 1) ? (unsigned int)args->zoom : 1u,
                      .shrink = (args->zoom < -1) ? (unsigned int)-args->zoom : 1u};
}

GameLens game_zoom_fitted(const GameZoomCfg *args)
{
    GameLens lens = game_zoom_lens(args);
    const unsigned long long pixels = (unsigned long long)args->width * args->height;
    while ((lens.shrink > 1u) && ((pixels * lens.shrink * lens.shrink) > GAME_ZOOM_PIXELS))
    {
        lens.shrink -= 1u;
    }
    return lens;
}

long long game_zoom_start(const GameZoomCfg *args)
{
    const long long half = ((long long)args->pixels * REDDO2D_FIXED(1)) / (2LL * args->scale);
    const long long least = GAME_ZOOM_LEAST + half;
    const long long most = GAME_ZOOM_MOST - half;
    const long long inside = (args->middle < least) ? least : ((args->middle > most) ? most : args->middle);
    const long long middle = (least > most) ? 0LL : inside;
    *args->middle_out = middle;
    const long long center = game_lens_floored((middle * args->scale) + (REDDO2D_FIXED(1) / 2), REDDO2D_FIXED(1));
    const long long left = (center - (long long)(args->pixels / 2u)) * REDDO2D_FIXED(1);
    const long long start = game_lens_floored(left, (long long)args->scale);
    return (start < GAME_ZOOM_LEAST) ? GAME_ZOOM_LEAST : start;
}

// 1 where the box covers half of the Scene at most, on each axis, at the zoom `zoom`
static int zoom_fits(const GameZoomCfg *args, int zoom)
{
    const GameLens lens = game_zoom_lens(&(GameZoomCfg){.zoom = zoom});
    return ((2LL * game_lens_pixels(&lens, args->box[2] - args->box[0], 0u)) <= (long long)args->width) &&
           ((2LL * game_lens_pixels(&lens, args->box[3] - args->box[1], 1u)) <= (long long)args->height);
}

int game_zoom_framed(const GameZoomCfg *args)
{
    int zoom = -s_shares[0];
    int nearer = game_zoom_nearer(&(GameZoomCfg){.zoom = zoom, .nearest = args->nearest});
    while ((nearer != zoom) && (nearer <= GAME_ZOOM_FRAMED) && zoom_fits(args, nearer))
    {
        zoom = nearer;
        nearer = game_zoom_nearer(&(GameZoomCfg){.zoom = zoom, .nearest = args->nearest});
    }
    return (zoom < -args->farthest) ? -args->farthest : zoom;
}

void game_zoom_box(const GameZoomCfg *args)
{
    const Reddo2dWorld *const world = args->world;
    const unsigned int row = args->row;
    PhysicsBox mask;
    EMBED_CALL(reddo2d_world.boxed, Reddo2dWorldCfg, .world_read = world, .row = row, .x = world->x[row],
               .y = world->y[row], .box_out = &mask);
    const int masked = (mask.right > mask.left) && (mask.bottom > mask.top);
    args->box_out[0] = masked ? (long long)mask.left : ((long long)world->x[row] - ZOOM_POINT);
    args->box_out[1] = masked ? (long long)mask.top : ((long long)world->y[row] - ZOOM_POINT);
    args->box_out[2] = masked ? (long long)mask.right : ((long long)world->x[row] + ZOOM_POINT);
    args->box_out[3] = masked ? (long long)mask.bottom : ((long long)world->y[row] + ZOOM_POINT);
}
