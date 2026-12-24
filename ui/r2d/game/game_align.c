// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// game_align.c: the commands that place the selected instance (game_align.h). A place goes in through the write of a
// drag, as a push on the grid does (game_tool_snap.c). A parent and its children go in through the write of a name
// (game_family.h). The module takes no memory
#include "game_align.h"
#include "game_camera.h"
#include "game_family.h"
#include "game_inspector.h"
#include "game_live.h"
#include "game_nested.h"
#include "game_tool.h"
#include "game_tool_group.h"

#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/transform.h"
#include "cellularum_laboro/cellularum_laboro.h"

// the commands, in the order of the menu
#define GAME_ALIGN_CENTER 0u
#define GAME_ALIGN_MOVE 1u
#define GAME_ALIGN_WITH 2u
#define GAME_ALIGN_VIEW 3u
#define GAME_ALIGN_TOGGLE 4u
#define GAME_ALIGN_COMMANDS 5u

static const char *const s_align_commands[GAME_ALIGN_COMMANDS] = {
    "center-on-children", "move-to-view", "align-with-view", "align-view-to-selected", "toggle-active-state"};

// a parent that goes to the middle of its children, with its new Transform in the room
typedef struct
{
    const Reddo2dGame *game;
    unsigned int index;
    Reddo2dTransform frame;
} GameAlignCenter;

// the place of the command `name` among the commands, GAME_ALIGN_COMMANDS where it is none of them
static unsigned int align_command(const char *name)
{
    unsigned int at = 0u;
    while ((at < GAME_ALIGN_COMMANDS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_align_commands[at],
                                                     .other = name, .cap = REDDO2D_CHAIN_BYTES))
    {
        at += 1u;
    }
    return at;
}

// The Transform in the room of the parent `index` at the mean place of its children, into `center`. 1, or 0 where it
// has no child
static int align_centered(const GameAlignCfg *args, GameAlignCenter *center)
{
    const Reddo2dGame *const game = &args->runner->play.game;
    embed_i64 across = 0;
    embed_i64 down = 0;
    embed_i64 count = 0;
    for (unsigned int at = args->index; at < game->count.placements; at += 1u)
    {
        Reddo2dTransform child = {0};
        if ((game->placements[at].parent == args->index) &&
            game_nested_frame(&(GameNestedCfg){.index = at, .frame_out = &child}))
        {
            across += child.x;
            down += child.y;
            count += 1;
        }
    }
    *center = (GameAlignCenter){.game = game, .index = args->index};
    if ((count == 0) || !game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &center->frame}))
    {
        return 0;
    }
    // a mean lies between the places of the children, which have 32 bits
    center->frame.x = (embed_i32)(across / count);
    center->frame.y = (embed_i32)(down / count);
    return 1;
}

// The new place of the instance `at` inside its parent. The instance is the parent that moves or one of its children.
// 1, or 0 where a parent with no area gives no way back
static int align_center_edited(const void *context, unsigned int at, GameNestEdit *edit_out)
{
    // Explicit cast reads the context as the parent that goes to the middle
    const GameAlignCenter *const center = (const GameAlignCenter *)context;
    Reddo2dTransform child = {0};
    Reddo2dTransform local = {0};
    const int reads =
        (at == center->index)
            ? game_nested_local(&(GameNestedCfg){.index = at, .frame = &center->frame, .local_out = &local})
            : (game_nested_frame(&(GameNestedCfg){.index = at, .frame_out = &child}) &&
               reddo2d_transform.in(&(Reddo2dTransformCfg){.parent = &center->frame, .world = &child, .out = &local}));
    const Reddo2dTransform before = {.x = center->game->placements[at].x, .y = center->game->placements[at].y};
    const Reddo2dTransform now = {.x = local.x, .y = local.y};
    EMBED_CALL(game_nest_line_moved, GameNestLineCfg, .now = &now, .before = &before, .edit_out = edit_out);
    return reads;
}

// The instance put at the middle of the Scene, with the turn 0 where `turned` is 1. A group goes there by one way, with
// its gizmo at that middle
static int align_moved(const GameAlignCfg *args, int turned)
{
    long long x = 0LL;
    long long y = 0LL;
    // a place of the camera is inside the places of a room, and a double holds it whole
    const int placed = EMBED_CALL(game_camera_middle, GameCameraCfg, .x_out = &x, .y_out = &y);
    const double value[GAME_TOOL_VALUES] = {[GAME_TOOL_X] = (double)x, [GAME_TOOL_Y] = (double)y};
    const unsigned int written = (1u << GAME_TOOL_X) | (1u << GAME_TOOL_Y) | (turned ? (1u << GAME_TOOL_ANGLE) : 0u);
    const GameToolCfg tool = {.runner = args->runner,
                              .index = args->index,
                              .key = args->key,
                              .value = value,
                              .written = written,
                              .drag = VIEW_DRAG_NONE};
    GamePose pose;
    const GameToolGroupCfg group = {.tool = &tool, .pose_out = &pose, .value = value, .turned = turned};
    return placed && (game_tool_group_pose(&group) ? game_tool_group_sent(&group) : game_tool_written(&tool));
}

// the middle of the Scene put at the instance
static int align_viewed(const GameAlignCfg *args)
{
    Reddo2dTransform frame = {0};
    long long x = 0LL;
    long long y = 0LL;
    int zoom = 0;
    if (!EMBED_CALL(game_camera_place, GameCameraCfg, .x_out = &x, .y_out = &y, .zoom_out = &zoom) ||
        !game_nested_frame(&(GameNestedCfg){.index = args->index, .frame_out = &frame}))
    {
        return 0;
    }
    const double place[3] = {(double)frame.x, (double)frame.y, (double)zoom};
    EMBED_CALL(game_camera_placed, GameCameraCfg, .place = place);
    return 1;
}

int game_align_named(const GameAlignCfg *args)
{
    return align_command(args->name) < GAME_ALIGN_COMMANDS;
}

int game_align_offered(const GameAlignCfg *args)
{
    if ((args->runner == NULL) || (args->index >= args->runner->play.game.count.placements))
    {
        return 0;
    }
    GameAlignCenter center;
    return (align_command(args->name) != GAME_ALIGN_CENTER) ||
           (!game_live_plays(&(GameLiveCfg){.runner = NULL}) && align_centered(args, &center));
}

int game_align_commanded(const GameAlignCfg *args)
{
    if (!game_align_offered(args))
    {
        return 0;
    }
    GameAlignCenter center;
    switch (align_command(args->name))
    {
    case GAME_ALIGN_CENTER:
        return align_centered(args, &center) &&
               (EMBED_CALL(game_family_written, GameFamilyCfg, .game = center.game, .key = args->key,
                           .index = args->index, .edited = align_center_edited, .context = &center) == REDDO2D_READ);
    case GAME_ALIGN_MOVE:
        return align_moved(args, 0);
    case GAME_ALIGN_WITH:
        return align_moved(args, 1);
    case GAME_ALIGN_VIEW:
        return align_viewed(args);
    case GAME_ALIGN_TOGGLE:
        return game_inspector_toggled(&(GameInspectorCfg){.game = &args->runner->play.game, .key = args->key});
    default:
        return 0;
    }
}
