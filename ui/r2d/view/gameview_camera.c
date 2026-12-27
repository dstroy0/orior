// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_camera.c: the pointer and the keys of the camera of the Scene (gameview_camera.h). The hold of a press is
// one static record, as that of the bar of the Game is (gameview_bar.c). The camera itself is part of the editor
// (ui/r2d/game/game_editor.c)
#include "gameview_camera.h"
#include "gameview_inspector.h"

#include "../../../includes/program/command_line/commands.h"
#include "../../../includes/window/input_event.h"
#include "../game/game_editor.h"
#include "../game/game_scene.h"
#include "cellularum_laboro/cellularum_laboro.h"

// what a press on the frame does until its release: nothing, a move of the room, or a zoom
#define CAMERA_FREE 0
#define CAMERA_PANS 1
#define CAMERA_ZOOMS 2

// the pixels of a drag that make one step of the zoom
#define CAMERA_DRAG 32

// the pixels that the pointer goes with the right button before the press is a drag
#define CAMERA_STILL 4

// the pixels of a dot of a dotted outline, and of the gap after it
#define CAMERA_DOT 2

// the pixels that an arrow key moves the camera, and the times that Shift makes them more
#define CAMERA_KEY 32
#define CAMERA_FAST 4

// The hold: what the press does, and the last place of the pointer. Then the place of the press, where the zoom stays,
// and the pixels of a zoom that made no step yet. Last whether the press can open the menu, and how the last right
// press ended
typedef struct
{
    int does;
    int from_x;
    int from_y;
    int pressed_x;
    int pressed_y;
    int rest;
    int still;
    int ended;
} GameviewCamera;

static GameviewCamera s_camera;

// an arrow key, and the way that the room moves on the Scene with it
typedef struct
{
    const char *name;
    int across;
    int down;
} CameraArrow;

static const CameraArrow s_arrows[] = {
    {"Left", CAMERA_KEY, 0}, {"Right", -CAMERA_KEY, 0}, {"Up", 0, CAMERA_KEY}, {"Down", 0, -CAMERA_KEY}};
#define CAMERA_ARROWS ((unsigned int)(EMBED_SIZEOF(s_arrows) / EMBED_SIZEOF(s_arrows[0])))

// the bytes of the word of Shift before the name of a key
#define CAMERA_SHIFT "Shift+"
#define CAMERA_SHIFT_BYTES (EMBED_SIZEOF(CAMERA_SHIFT) - 1u)

int gameview_camera_pressed(const GameviewCameraCfg *args)
{
    const WorkCfg *const work = args->work;
    const unsigned int both = MOD_CONTROL | MOD_ALT;
    const int alted = (work->mods & MOD_ALT) != 0u;
    const int zooms = (args->button == BUTTON_RIGHT) && alted;
    const int views = EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u) == R2D_SCENE_TOOL_VIEW;
    const int pans = (args->button != BUTTON_LEFT) || views || ((work->mods & both) == both);
    s_camera =
        (GameviewCamera){.does = zooms ? CAMERA_ZOOMS : (pans ? CAMERA_PANS : CAMERA_FREE),
                         .from_x = work->x,
                         .from_y = work->y,
                         .pressed_x = work->x - args->place.x,
                         .pressed_y = work->y - args->place.y,
                         .still = (args->button == BUTTON_RIGHT) && !zooms,
                         .ended = (args->button == BUTTON_RIGHT) ? GAMEVIEW_CAMERA_DRAGGED : GAMEVIEW_CAMERA_NONE};
    return s_camera.does != CAMERA_FREE;
}

int gameview_camera_moved(const GameviewCameraCfg *args)
{
    if (s_camera.does == CAMERA_FREE)
    {
        return 0;
    }
    const int across = args->work->x - s_camera.from_x;
    const int down = args->work->y - s_camera.from_y;
    const int way = gameview_scaled(args->work, CAMERA_STILL);
    if (s_camera.still && (across <= way) && (across >= -way) && (down <= way) && (down >= -way))
    {
        return 1;
    }
    s_camera.still = 0;
    s_camera.from_x = args->work->x;
    s_camera.from_y = args->work->y;
    if (s_camera.does == CAMERA_PANS)
    {
        EMBED_CALL(r2d_game_camera.panned, R2dGameEditorCfg, .x = across, .y = down);
        return 1;
    }
    s_camera.rest += across + down;
    const int steps = s_camera.rest / CAMERA_DRAG;
    s_camera.rest -= steps * CAMERA_DRAG;
    EMBED_CALL(r2d_game_camera.zoomed, R2dGameEditorCfg, .steps = steps, .x = s_camera.pressed_x,
               .y = s_camera.pressed_y);
    return 1;
}

void gameview_camera_released(const GameviewCameraCfg *args)
{
    (void)args;
    s_camera.does = CAMERA_FREE;
    s_camera.ended = s_camera.still ? GAMEVIEW_CAMERA_STILL : s_camera.ended;
}

int gameview_camera_ended(const GameviewCameraCfg *args)
{
    (void)args;
    const int ended = s_camera.ended;
    s_camera.ended = GAMEVIEW_CAMERA_NONE;
    s_camera.still = 0;
    return ended;
}

void gameview_camera_wheel(const GameviewCameraCfg *args)
{
    const WorkCfg *const work = args->work;
    EMBED_CALL(r2d_game_camera.zoomed, R2dGameEditorCfg, .steps = (work->rows < 0) ? 1 : ((work->rows > 0) ? -1 : 0),
               .x = work->x - args->place.x, .y = work->y - args->place.y);
}

int gameview_camera_keyed(const GameviewCameraCfg *args)
{
    const int fast =
        EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = args->name, .cap = LABEL_MAX_LEN, .other = CAMERA_SHIFT);
    const char *const name = args->name + (fast ? CAMERA_SHIFT_BYTES : 0u);
    const int times = fast ? CAMERA_FAST : 1;
    for (unsigned int at = 0u; at < CAMERA_ARROWS; at += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = s_arrows[at].name, .cap = LABEL_MAX_LEN))
        {
            EMBED_CALL(r2d_game_camera.panned, R2dGameEditorCfg, .x = s_arrows[at].across * times,
                       .y = s_arrows[at].down * times);
            return 1;
        }
    }
    return 0;
}

// The part of the side `side` of an outline inside the Scene, in `color`. A dotted side has a dot at its start, and
// each dot stays at its place where the Scene cuts the side
static void camera_side_draw(const WorkCfg *work, Rect side, Color color, int dotted)
{
    const Rect cut = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = side, .other = work->rect);
    if (!dotted)
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster, .rect = cut, .color = color);
        return;
    }
    const int across = side.height == 1;
    const int step = 2 * CAMERA_DOT;
    const int skipped = (across ? (cut.x - side.x) : (cut.y - side.y)) / step;
    const int length = across ? cut.width : cut.height;
    for (int at = 0; at <= (length + step); at += step)
    {
        const int way = (skipped * step) + at;
        const Rect dot =
            across ? (Rect){side.x + way, side.y, CAMERA_DOT, 1} : (Rect){side.x, side.y + way, 1, CAMERA_DOT};
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = dot, .other = cut),
                   .color = color);
    }
}

// the outline of `box` of the frame at `place`, in `color`, no further than the Scene
static void camera_outline_draw(const WorkCfg *work, Rect place, CompositorRect box, Color color, int dotted)
{
    const int left = place.x + box.x;
    const int top = place.y + box.y;
    const int right = left + box.width - 1;
    const int bottom = top + box.height - 1;
    const Rect edges[4] = {{left, top, box.width, 1},
                           {left, bottom, box.width, 1},
                           {left, top, 1, box.height},
                           {right, top, 1, box.height}};
    for (unsigned int edge = 0u; edge < 4u; edge += 1u)
    {
        camera_side_draw(work, edges[edge], color, dotted);
    }
}

void gameview_camera_draw(const GameviewCameraCfg *args)
{
    const Palette *const palette = args->work->palette;
    // the green of a mark, as the axis of the gizmo that goes up has it
    const Color green = palette->mark[1];
    camera_outline_draw(args->work, args->place, args->shown->room, palette->guide, 0);
    camera_outline_draw(args->work, args->place, args->shown->visible, green, 0);
    camera_outline_draw(args->work, args->place, args->shown->view, green, 1);
}
