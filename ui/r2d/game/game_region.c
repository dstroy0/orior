// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_region.c: the rectangle of the Scene and the outlines of the selection (game_region.h). The state is one static
// record, as that of the tools is (game_tool.c). Its two tables have the bound of the instances of a game
#include "game_region.h"
#include "game_handle.h"
#include "game_picks.h"
#include "game_tool.h"
#include "game_tree.h"

// the pixels that the pointer goes before a press is a drag, as in the Scene (gameview_camera.c)
#define REGION_STILL 4

// The press. First whether a rectangle is on, and whether an instance waits for the release. Then that instance and the
// way that it joins, the place of the press and the place of the pointer. Then a byte for each instance that the
// selection had at the press. Last the marks of the last draw or of the last move
typedef struct
{
    int on;
    int waits;
    unsigned int index;
    unsigned int how;
    int from[2];
    int to[2];
    unsigned char before[REDDO2D_INSTANCES];
    unsigned char marks[REDDO2D_INSTANCES];
} GameRegion;

static GameRegion s_region;

void game_region_cleared(const R2dGameRegionCfg *args)
{
    (void)args;
    s_region.on = 0;
    s_region.waits = 0;
}

void game_region_begun(const R2dGameRegionCfg *args)
{
    s_region.on = 1;
    s_region.waits = 0;
    s_region.how = args->how;
    s_region.from[0] = args->x;
    s_region.from[1] = args->y;
    s_region.to[0] = args->x;
    s_region.to[1] = args->y;
    r2d_game_picks.marked(&(R2dGamePicksCfg){.count = REDDO2D_INSTANCES, .tops_out = s_region.before});
}

void game_region_waits(const R2dGameRegionCfg *args)
{
    s_region.on = 0;
    s_region.waits = 1;
    s_region.index = args->index;
    s_region.how = args->how;
    s_region.from[0] = args->x;
    s_region.from[1] = args->y;
}

int r2d_game_region_boxed(const R2dGameRegionCfg *args)
{
    if (!s_region.on || ((s_region.from[0] == s_region.to[0]) && (s_region.from[1] == s_region.to[1])))
    {
        return 0;
    }
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const int back = s_region.to[axis] < s_region.from[axis];
        args->box_out[axis] = back ? s_region.to[axis] : s_region.from[axis];
        args->box_out[axis + 2u] = back ? s_region.from[axis] : s_region.to[axis];
    }
    return 1;
}

// 1 where a line across the way `x`, `y` parts the four points of `one` from the four points of `other`
static int region_parted(int one[4][2], int other[4][2], long long x, long long y)
{
    long long least[2] = {0LL, 0LL};
    long long most[2] = {0LL, 0LL};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const long long reach[2] = {(one[at][0] * x) + (one[at][1] * y), (other[at][0] * x) + (other[at][1] * y)};
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            least[side] = ((at == 0u) || (reach[side] < least[side])) ? reach[side] : least[side];
            most[side] = ((at == 0u) || (reach[side] > most[side])) ? reach[side] : most[side];
        }
    }
    return (most[0] < least[1]) || (most[1] < least[0]);
}

// 1 where the box of four corners `corner` touches the rectangle `box`. Two shapes with no dent are apart only where a
// line along a side of one of them parts them
static int region_touches(int corner[4][2], const int box[4])
{
    int square[4][2] = {{box[0], box[1]}, {box[2], box[1]}, {box[2], box[3]}, {box[0], box[3]}};
    int parted = region_parted(corner, square, 1LL, 0LL) || region_parted(corner, square, 0LL, 1LL);
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const long long across = (long long)corner[side + 1u][0] - corner[side][0];
        const long long down = (long long)corner[side + 1u][1] - corner[side][1];
        parted = parted || region_parted(corner, square, -down, across);
    }
    return !parted;
}

// 1 where the instance `index` shows in the Scene. The place of its handle goes into `handle`, and its box into `gizmo`
static int region_shows(const R2dGameRegionCfg *args, unsigned int index, R2dGameEditorHandle *handle,
                        R2dSceneGizmo *gizmo)
{
    const GameToolCfg tool = {.runner = args->runner, .lens = args->lens, .index = index, .gizmo_out = gizmo};
    return game_handle_of(
               &(GameHandleCfg){.runner = args->runner, .lens = args->lens, .index = index, .handle_out = handle}) &&
           (handle->hidden == 0u) && game_tool_box(&tool);
}

// 1 where the instance `index` touches the rectangle `box`
static int region_has(const R2dGameRegionCfg *args, unsigned int index, const int box[4])
{
    R2dGameEditorHandle handle;
    R2dSceneGizmo gizmo;
    if (!region_shows(args, index, &handle, &gizmo) || EMBED_CALL(r2d_game_tree.barred, R2dGameTreeCfg, .index = index))
    {
        return 0;
    }
    return gizmo.boxed ? region_touches(gizmo.corner, box)
                       : ((handle.x >= box[0]) && (handle.x <= box[2]) && (handle.y >= box[1]) && (handle.y <= box[3]));
}

int game_region_moved(const R2dGameRegionCfg *args)
{
    const int across = args->x - s_region.from[0];
    const int down = args->y - s_region.from[1];
    s_region.waits = s_region.waits && (across <= REGION_STILL) && (across >= -REGION_STILL) &&
                     (down <= REGION_STILL) && (down >= -REGION_STILL);
    if (!s_region.on)
    {
        return 0;
    }
    s_region.to[0] = args->x;
    s_region.to[1] = args->y;
    int box[4];
    const int boxed = r2d_game_region_boxed(&(R2dGameRegionCfg){.box_out = box});
    const unsigned int count = args->runner->play.game.count.placements;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int before = s_region.before[at] == R2D_GAME_REGION_CHOSEN;
        const int has = boxed && region_has(args, at, box);
        const int is = ((s_region.how == R2D_GAME_PICK_TURNED) && has) ? !before : (before || has);
        s_region.marks[at] = is ? R2D_GAME_REGION_CHOSEN : R2D_GAME_REGION_NONE;
    }
    return r2d_game_picks.given(&(R2dGamePicksCfg){.count = count, .marks = s_region.marks});
}

int game_region_released(const R2dGameRegionCfg *args)
{
    const int waits = s_region.waits;
    game_region_cleared(args);
    return waits && r2d_game_picks.pressed(&(R2dGamePicksCfg){.index = s_region.index, .how = s_region.how});
}

unsigned int game_region_marks(const R2dGameRegionCfg *args)
{
    const unsigned int count = args->runner->play.game.count.placements;
    r2d_game_picks.marked(&(R2dGamePicksCfg){.count = count, .tops_out = s_region.marks});
    return count;
}

unsigned int r2d_game_region_mark(const R2dGameRegionCfg *args)
{
    return s_region.marks[args->index];
}

int game_region_outline(const R2dGameRegionCfg *args)
{
    R2dGameEditorHandle handle;
    R2dSceneGizmo gizmo;
    if ((s_region.marks[args->index] == R2D_GAME_REGION_NONE) || !region_shows(args, args->index, &handle, &gizmo) ||
        !gizmo.boxed)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        args->corner_out[at][0] = gizmo.corner[at][0];
        args->corner_out[at][1] = gizmo.corner[at][1];
    }
    return 1;
}
