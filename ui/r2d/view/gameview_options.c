// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gameview_options.c: the overlay View Options of the Scene (gameview_options.h). The table of the controls and their
// draw copy those of Grid and Snap (gameview_snap.c)
#include "gameview_options.h"
#include "gameview.h"
#include "gameview_inspector.h"
#include "gameview_snap.h"
#include "gameview_tool.h"

#include "../../../includes/text/messages/messages.h"
#include "../../../includes/window/icons.h"
#include "../game/game_editor.h"
#include "../game/game_hierarchy.h"
#include "cellularum_laboro/cellularum_laboro.h"

// the width of the count of the hidden rows, of a row of the panel and of the end of an isolation, in unscaled pixels
#define OPTIONS_COUNT_WIDTH 28
#define OPTIONS_ROW_WIDTH 150
#define OPTIONS_EXIT_WIDTH 170

// the bytes of a word, with the 0 at the end
#define OPTIONS_WORD_BYTES 48u

// A control: its switch in game_editor.h, R2D_OPTIONS for the eyes and for the end of an isolation. Then its icon, and
// the message of its word, EMBED_NULL for none
typedef struct
{
    unsigned int option;
    const char *icon;
    const char *word;
} OptionsControl;

static const OptionsControl s_controls[R2D_GAMEVIEW_OPTIONS_CONTROLS] = {
    {R2D_OPTION_LIT, "light", EMBED_NULL},
    {R2D_OPTIONS, "view", EMBED_NULL},
    {R2D_OPTION_GIZMOS, "gizmos", EMBED_NULL},
    {R2D_OPTION_OPEN, "down", EMBED_NULL},
    {R2D_OPTION_INSTANCES, "check", "r2d.options-instances"},
    {R2D_OPTION_LIGHTS, "check", "r2d.options-lights"},
    {R2D_OPTION_COLLIDERS, "check", "r2d.options-colliders"},
    {R2D_OPTION_BONES, "check", "r2d.options-bones"},
    {R2D_OPTION_LIMITS, "check", "r2d.options-limits"},
    {R2D_OPTION_SHAPES, "check", "r2d.options-shapes"},
    {R2D_OPTION_CAMERA, "check", "r2d.options-camera"},
    {R2D_OPTION_OUTLINE, "check", "r2d.options-outline"},
    {R2D_OPTIONS, "close", "r2d.options-exit"}};

// the state of the eyes
static R2dGameTreeEyes options_eyes(void)
{
    R2dGameTreeEyes eyes;
    EMBED_CALL(r2d_game_tree.eyes, R2dGameTreeCfg, .eyes_out = &eyes);
    return eyes;
}

void gameview_options_laid(const GameviewOptionsCfg *args)
{
    const WorkCfg *const work = args->work;
    const Rect panel = args->panel;
    const int pad = gameview_scaled(work, R2D_GAMEVIEW_PAD);
    const int side = gameview_scaled(work, R2D_GAMEVIEW_TOOL_BUTTON);
    const int count = gameview_scaled(work, OPTIONS_COUNT_WIDTH);
    const int row = gameview_scaled(work, OPTIONS_ROW_WIDTH);
    const int exit = gameview_scaled(work, OPTIONS_EXIT_WIDTH);
    const int open = EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = R2D_OPTION_OPEN);
    const int isolating = options_eyes().isolating != 0u;
    Rect snaps[R2D_GAMEVIEW_SNAP_CONTROLS];
    EMBED_CALL(gameview_snap.laid, GameviewSnapCfg, .work = work, .panel = panel, .rects_out = snaps);
    const Rect last = snaps[R2D_GAMEVIEW_SNAP_BAR - 1u];
    const int right = panel.x + panel.width - pad;
    const int left = right - (4 * side) - count;
    // a control of Grid and Snap that has no width still has its place, and thus tells where the others end
    const int line = (left < (last.x + last.width + pad)) ? (side + pad) : 0;
    const int top = panel.y + pad + line;
    for (unsigned int at = 0u; at < R2D_GAMEVIEW_OPTIONS_CONTROLS; at += 1u)
    {
        // a control is one of a few, far inside an int
        const int past = (at > R2D_GAMEVIEW_OPTIONS_EYES) ? count : 0;
        Rect rect = {left + ((int)at * side) + past, top, side + ((at == R2D_GAMEVIEW_OPTIONS_EYES) ? count : 0), side};
        int shows = 1;
        if (at == R2D_GAMEVIEW_OPTIONS_EXIT)
        {
            rect = (Rect){panel.x + ((panel.width - exit) / 2), panel.y + (2 * pad) + (2 * side), exit, side};
            shows = isolating;
        }
        else if (at >= R2D_GAMEVIEW_OPTIONS_KINDS)
        {
            const int down = (int)(at - R2D_GAMEVIEW_OPTIONS_KINDS) + 1;
            rect = (Rect){right - row, top + (down * side), row, side};
            shows = open;
        }
        const int fits = shows && (rect.x >= panel.x) && ((rect.x + rect.width) <= (panel.x + panel.width)) &&
                         ((rect.y + rect.height) <= (panel.y + panel.height));
        args->rects_out[at] = fits ? rect : (Rect){rect.x, rect.y, 0, 0};
    }
}

// the icon `icon` in the square at the left of `rect`, in `color`
static void options_icon_draw(const WorkCfg *work, Rect rect, const char *icon, Color color)
{
    const int side = gameview_scaled(work, R2D_GAMEVIEW_TOOL_ICON);
    // the side of an icon is far inside an int and stays positive at any scale
    const RasterMask *const mask_bits =
        (EMBED_CALL(window_icons.ready, IconsCfg))
            ? EMBED_CALL(window_icons.icon, IconsCfg, .name = icon, .size = (unsigned int)side,
                         .stroke = ICON_STROKE * (float)side / ICON_UNITS)
            : EMBED_NULL;
    if (mask_bits != EMBED_NULL)
    {
        EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = mask_bits,
                   .x = rect.x + ((rect.height - side) / 2), .y = rect.y + ((rect.height - side) / 2), .color = color,
                   .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = work->rect));
    }
}

// The control `at` drawn in `rect`. A switch of the overlay that is on is lit, and one of the panel shows its check
static void options_control_draw(const WorkCfg *work, const R2dGameTreeEyes *eyes, unsigned int at, Rect rect)
{
    const OptionsControl *const control = &s_controls[at];
    const Palette *const palette = work->palette;
    const int eyed = at == R2D_GAMEVIEW_OPTIONS_EYES;
    const int on =
        eyed ? (eyes->opened == 0u) : EMBED_CALL(r2d_scene_options.on, R2dSceneOptionsCfg, .at = control->option);
    const int lit = on && (at < R2D_GAMEVIEW_OPTIONS_KINDS);
    const Color color = lit ? palette->well : palette->text;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = rect, .other = work->rect),
               .color = lit ? palette->signal : palette->surface);
    if (on || (at < R2D_GAMEVIEW_OPTIONS_KINDS) || (at == R2D_GAMEVIEW_OPTIONS_EXIT))
    {
        options_icon_draw(work, rect, control->icon, color);
    }
    char word[OPTIONS_WORD_BYTES];
    VerbaLinea line = mmgr_line_over(word, OPTIONS_WORD_BYTES);
    if (eyed)
    {
        mmgr_line_decimal(&line, eyes->hidden, 1u);
    }
    else if (control->word != EMBED_NULL)
    {
        mmgr_line_put(&line, command_line_message(control->word));
    }
    const unsigned long long length = mmgr_line_finish(&line);
    if (length != 0ULL)
    {
        const Rect room = {rect.x + rect.height, rect.y, rect.width - rect.height, rect.height};
        gameview_text_draw(work, room, word, length, color,
                           EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = room, .other = work->rect));
    }
}

void gameview_options_draw(const GameviewOptionsCfg *args)
{
    const R2dGameTreeEyes eyes = options_eyes();
    Rect rects[R2D_GAMEVIEW_OPTIONS_CONTROLS];
    GameviewOptionsCfg laid = *args;
    laid.rects_out = rects;
    gameview_options_laid(&laid);
    for (unsigned int at = 0u; at < R2D_GAMEVIEW_OPTIONS_CONTROLS; at += 1u)
    {
        if (rects[at].width != 0)
        {
            options_control_draw(args->work, &eyes, at, rects[at]);
        }
    }
}

int gameview_options_hit(const GameviewOptionsCfg *args)
{
    Rect rects[R2D_GAMEVIEW_OPTIONS_CONTROLS];
    GameviewOptionsCfg laid = *args;
    laid.rects_out = rects;
    gameview_options_laid(&laid);
    for (unsigned int at = 0u; at < R2D_GAMEVIEW_OPTIONS_CONTROLS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = rects[at], .x = args->work->x,
                       .y = args->work->y))
        {
            *args->work->index_out = R2D_GAMEVIEW_OPTIONS + at;
            return 1;
        }
    }
    return 0;
}

int gameview_options_pressed(const GameviewOptionsCfg *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_GAMEVIEW_OPTIONS) || (index >= (R2D_GAMEVIEW_OPTIONS + R2D_GAMEVIEW_OPTIONS_CONTROLS)))
    {
        return 0;
    }
    const unsigned int at = index - R2D_GAMEVIEW_OPTIONS;
    if (at == R2D_GAMEVIEW_OPTIONS_EXIT)
    {
        EMBED_CALL(r2d_scene_visibility.isolated, R2dGameEditorCfg, .key = EMBED_NULL);
    }
    else if (at == R2D_GAMEVIEW_OPTIONS_EYES)
    {
        EMBED_CALL(r2d_scene_visibility.opened, R2dGameEditorCfg, .key = EMBED_NULL);
    }
    else
    {
        EMBED_CALL(r2d_scene_options.switched, R2dSceneOptionsCfg, .at = s_controls[at].option);
    }
    return 1;
}
