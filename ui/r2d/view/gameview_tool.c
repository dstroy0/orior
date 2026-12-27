// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_tool.c: the overlays and the gizmo of the tools of the Scene (gameview_tool.h). The layout copies the bar of
// the Game (gameview_bar.c), and the icon of a button copies the toolbar (r2d.c). The colors are those of the
// Unity editor: red across, green up, and blue for a turn and for the box. The part that a press holds is yellow
#include "gameview_tool.h"
#include "gameview.h"
#include "gameview_inspector.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/window/icons.h"
#include "cellularum_laboro/cellularum_laboro.h"

// the lines of the ring of a gizmo, and the side of the square at an end of a gizmo in unscaled pixels
#define TOOL_RING_LINES 64u
#define TOOL_END 7

// the length of the head of an arrow and half of its width, in parts of the axis
#define TOOL_HEAD_LONG 0.16
#define TOOL_HEAD_WIDE 0.06

// the bytes of the word of a setting, with the 0 at the end
#define TOOL_WORD_BYTES 32u

// the icons of the tools, in their order
static const char *const s_icons[R2D_SCENE_TOOLS] = {"hand", "move", "rotate", "scale", "rect", "transform"};

// the word of the setting `at` as it is on now
static const char *tool_word(unsigned int at)
{
    if (at == R2D_GAMEVIEW_TOOL_PLACE)
    {
        const int center = EMBED_CALL(r2d_scene_tool.centered, R2dSceneToolCfg, .tool = 0u);
        return command_line_message(center ? "r2d.tool-center" : "r2d.tool-pivot");
    }
    const int global = EMBED_CALL(r2d_scene_tool.global, R2dSceneToolCfg, .tool = 0u);
    return command_line_message(global ? "r2d.tool-global" : "r2d.tool-local");
}

int gameview_tool_size(const GameviewToolCfg *args)
{
    return gameview_scaled(args->work, R2D_GAMEVIEW_TOOL_AXIS);
}

void gameview_tool_laid(const GameviewToolCfg *args)
{
    const WorkCfg *const work = args->work;
    const Rect panel = args->panel;
    const int pad = gameview_scaled(work, R2D_GAMEVIEW_PAD);
    const int side = gameview_scaled(work, R2D_GAMEVIEW_TOOL_BUTTON);
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size = (unsigned int)gameview_scaled(work, (int)R2D_GAMEVIEW_TEXT_SIZE);
    int x = panel.x + pad + side + pad;
    for (unsigned int at = 0u; at < R2D_GAMEVIEW_TOOL_CONTROLS; at += 1u)
    {
        // a tool is one of six, far inside an int
        Rect rect = {panel.x + pad, panel.y + pad + ((int)at * side), side, side};
        if (at >= R2D_SCENE_TOOLS)
        {
            const char *const word = tool_word(at);
            const float wide =
                EMBED_CALL(window_glyphs.ready, GlyphsCfg)
                    ? EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .face = FACE_HEAD, .size = size,
                                 .text = word,
                                 .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = TOOL_WORD_BYTES))
                    : 0.0f;
            // a word is a few dozen pixels wide, far inside an int
            rect = (Rect){x, panel.y + pad, (int)wide + 1 + (2 * pad), side};
            x += rect.width;
        }
        const int fits =
            ((rect.x + rect.width) <= (panel.x + panel.width)) && ((rect.y + rect.height) <= (panel.y + panel.height));
        args->rects_out[at] = fits ? rect : (Rect){rect.x, rect.y, 0, 0};
    }
}

// `rect` filled with `color`, no further than the Scene
static void tool_fill(const WorkCfg *work, Rect rect, Color color)
{
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = work->rect),
               .color = color);
}

// a line of the gizmo over the frame at `place`, from `from` to `to`
static void tool_line(const GameviewToolCfg *args, const int from[2], const int to[2], Color color)
{
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = args->work->raster, .color = color,
               .x0 = args->place.x + from[0], .y0 = args->place.y + from[1], .x1 = args->place.x + to[0],
               .y1 = args->place.y + to[1], .clip = args->work->rect);
}

// a whole square of the gizmo round `at`
static void tool_square(const GameviewToolCfg *args, const int at[2], Color color)
{
    const int side = gameview_scaled(args->work, TOOL_END);
    tool_fill(args->work, (Rect){args->place.x + at[0] - (side / 2), args->place.y + at[1] - (side / 2), side, side},
              color);
}

// The axis from `middle` to `end`, with the head of an arrow where `headed` is 1, and else with a square. An axis of no
// length draws nothing
static void tool_axis_draw(const GameviewToolCfg *args, const int middle[2], const int end[2], int headed, Color color)
{
    const double across = (double)end[0] - middle[0];
    const double down = (double)end[1] - middle[1];
    if ((end[0] == middle[0]) && (end[1] == middle[1]))
    {
        return;
    }
    tool_line(args, middle, end, color);
    if (!headed)
    {
        tool_square(args, end, color);
        return;
    }
    // the head is two lines back from the end and one across, a part of the axis, and far inside an int
    const double back_x = (double)end[0] - (across * TOOL_HEAD_LONG);
    const double back_y = (double)end[1] - (down * TOOL_HEAD_LONG);
    const int one[2] = {(int)arith_round_whole(back_x - (down * TOOL_HEAD_WIDE)),
                        (int)arith_round_whole(back_y + (across * TOOL_HEAD_WIDE))};
    const int other[2] = {(int)arith_round_whole(back_x + (down * TOOL_HEAD_WIDE)),
                          (int)arith_round_whole(back_y - (across * TOOL_HEAD_WIDE))};
    tool_line(args, end, one, color);
    tool_line(args, end, other, color);
    tool_line(args, one, other, color);
}

// the ring of the radius `ring` round `middle`
static void tool_ring_draw(const GameviewToolCfg *args, const int middle[2], int ring, Color color)
{
    int from[2] = {middle[0] + ring, middle[1]};
    for (unsigned int at = 1u; at <= TOOL_RING_LINES; at += 1u)
    {
        const double turn = (2.0 * ARITH_PI * (double)at) / (double)TOOL_RING_LINES;
        // a place of the ring is a few dozen pixels from its middle, far inside an int
        const int to[2] = {middle[0] + (int)arith_round_whole(arith_cos(turn) * (double)ring),
                           middle[1] - (int)arith_round_whole(arith_sin(turn) * (double)ring)};
        tool_line(args, from, to, color);
        from[0] = to[0];
        from[1] = to[1];
    }
}

void gameview_tool_gizmo(const GameviewToolCfg *args)
{
    const Palette *const palette = args->work->palette;
    R2dSceneGizmo gizmo;
    if (!EMBED_CALL(r2d_scene_tool.gizmo, R2dSceneToolCfg, .size = gameview_tool_size(args), .gizmo_out = &gizmo))
    {
        return;
    }
    const int middle[2] = {gizmo.x, gizmo.y};
    const Color held = palette->warning;
    const Color red = palette->mark[0];
    const Color green = palette->mark[1];
    if (gizmo.ring != 0)
    {
        tool_ring_draw(args, middle, gizmo.ring, (gizmo.grip == R2D_SCENE_GRIP_TURN) ? held : palette->link);
    }
    tool_axis_draw(args, middle, gizmo.wider, 0, (gizmo.grip == R2D_SCENE_GRIP_WIDER) ? held : red);
    tool_axis_draw(args, middle, gizmo.taller, 0, (gizmo.grip == R2D_SCENE_GRIP_TALLER) ? held : green);
    tool_axis_draw(args, middle, gizmo.across, 1, (gizmo.grip == R2D_SCENE_GRIP_ACROSS) ? held : red);
    tool_axis_draw(args, middle, gizmo.up, 1, (gizmo.grip == R2D_SCENE_GRIP_UP) ? held : green);
    if (gizmo.tool == R2D_SCENE_TOOL_SCALE)
    {
        tool_square(args, middle, (gizmo.grip == R2D_SCENE_GRIP_SCALE) ? held : palette->text);
    }
    for (unsigned int corner = 0u; (gizmo.boxed != 0) && (corner < 4u); corner += 1u)
    {
        const int boxed = (gizmo.grip >= R2D_SCENE_GRIP_BOX) && (gizmo.grip <= R2D_SCENE_GRIP_BOX_LAST);
        const Color color = boxed ? held : palette->link;
        tool_line(args, gizmo.corner[corner], gizmo.corner[(corner + 1u) % 4u], color);
        tool_square(args, gizmo.corner[corner], color);
    }
}

void gameview_tool_draw(const GameviewToolCfg *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    Rect rects[R2D_GAMEVIEW_TOOL_CONTROLS];
    GameviewToolCfg laid = *args;
    laid.rects_out = rects;
    gameview_tool_laid(&laid);
    const unsigned int picked = EMBED_CALL(r2d_scene_tool.picked, R2dSceneToolCfg, .tool = 0u);
    const int pad = gameview_scaled(work, R2D_GAMEVIEW_PAD);
    const int side = gameview_scaled(work, R2D_GAMEVIEW_TOOL_ICON);
    for (unsigned int at = 0u; at < R2D_GAMEVIEW_TOOL_CONTROLS; at += 1u)
    {
        const Rect rect = rects[at];
        if (rect.width == 0)
        {
            continue;
        }
        const int lit = at == picked;
        const Color color = lit ? palette->well : palette->text;
        tool_fill(work, rect, lit ? palette->signal : palette->surface);
        if (at >= R2D_SCENE_TOOLS)
        {
            const char *const word = tool_word(at);
            gameview_text_draw(work, (Rect){rect.x + pad, rect.y, rect.width - pad, rect.height}, word,
                               EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = TOOL_WORD_BYTES), color,
                               work->rect);
            continue;
        }
        // the side of an icon is far inside an int and stays positive at any scale
        const RasterMask *const mask_bits =
            (EMBED_CALL(window_icons.ready, IconsCfg))
                ? EMBED_CALL(window_icons.icon, IconsCfg, .name = s_icons[at], .size = (unsigned int)side,
                             .stroke = ICON_STROKE * (float)side / ICON_UNITS)
                : EMBED_NULL;
        if (mask_bits != EMBED_NULL)
        {
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = mask_bits,
                       .x = rect.x + ((rect.width - side) / 2), .y = rect.y + ((rect.height - side) / 2),
                       .color = color,
                       .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = work->rect));
        }
    }
}

int gameview_tool_hit(const GameviewToolCfg *args)
{
    Rect rects[R2D_GAMEVIEW_TOOL_CONTROLS];
    GameviewToolCfg laid = *args;
    laid.rects_out = rects;
    gameview_tool_laid(&laid);
    for (unsigned int at = 0u; at < R2D_GAMEVIEW_TOOL_CONTROLS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = rects[at], .x = args->work->x,
                       .y = args->work->y))
        {
            *args->work->index_out = R2D_GAMEVIEW_TOOLS + at;
            return 1;
        }
    }
    return 0;
}

int gameview_tool_pressed(const GameviewToolCfg *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_GAMEVIEW_TOOLS) || (index >= (R2D_GAMEVIEW_TOOLS + R2D_GAMEVIEW_TOOL_CONTROLS)))
    {
        return 0;
    }
    const unsigned int at = index - R2D_GAMEVIEW_TOOLS;
    if (at == R2D_GAMEVIEW_TOOL_PLACE)
    {
        EMBED_CALL(r2d_scene_tool.centering, R2dSceneToolCfg, .tool = 0u);
    }
    else if (at == R2D_GAMEVIEW_TOOL_AXES)
    {
        EMBED_CALL(r2d_scene_tool.globalizing, R2dSceneToolCfg, .tool = 0u);
    }
    else
    {
        EMBED_CALL(r2d_scene_tool.used, R2dSceneToolCfg, .tool = at);
    }
    return 1;
}
