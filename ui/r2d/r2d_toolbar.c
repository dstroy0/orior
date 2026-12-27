// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_toolbar.c: the toolbar of r2d and the tools of its strip
#include "r2d_parts.h"

// The toolbar of r2d, a row under the titles of the bar. Play, Pause and Step stand at its middle, as in
// the Unity editor. The row is that of the reader's toolbar of tab, and the shape copies its drawing
// (ui/gui/src/reader_bar.c).
//
// Each button runs its command of the menus. Play and Pause are lit while they are on, and a button of no use now shows
// faded. A game plays its world, and a skeleton plays its animation. A pause of a skeleton keeps the way that the
// animation went, and the pause taken off goes on that way

int r2d_toolbar_pressed(const R2dCfg *args)
{
    const unsigned int at = r2d_toolbar_hit(args->r2d, args->input);
    if ((at == TOOLBAR_BUTTONS) || (args->input->button != BUTTON_LEFT))
    {
        return at < TOOLBAR_BUTTONS;
    }
    if (!EMBED_CALL(r2d_toolbar_off, R2dReadCfg, .r2d = args->r2d, .text = r2d_toolbar_entry(at)->command))
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = args->r2d, .text = r2d_toolbar_entry(at)->command,
                         .asking = 1);
    }
    return 1;
}

void r2d_toolbar_moved(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const unsigned int at = (args->input != EMBED_NULL) ? r2d_toolbar_hit(r2d, args->input) : TOOLBAR_BUTTONS;
    r2d->owed = (at != r2d->toolbar_pointed) || r2d->owed;
    r2d->toolbar_pointed = at;
}

// The Play, the Pause or the Step of the animation of a skeleton. The foot shows in animate mode alone, and thus a play
// puts the editor in that mode
static void toolbar_skeleton_run(R2d *r2d, unsigned int at)
{
    const unsigned long long now_ms = clock_milliseconds();
    // two commands can come between two frames, and thus the code reads the state of the editor here again
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .key = EMBED_NULL, .shown_out = &r2d->shown);
    const int way = r2d->shown.playing;
    const int held = r2d->paused_way;
    if (at == TOOLBAR_PLAY)
    {
        r2d->paused_way = 0;
        if (held == 0)
        {
            EMBED_CALL(r2d_skeleton_editor.moded, R2dSkeletonEditorCfg, .mode = R2D_SKELETON_EDITOR_ANIMATE);
            // a play that goes backward ends as one that goes forward does
            (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg,
                             .control = (way < 0) ? R2D_SKELETON_EDITOR_REVERSE : R2D_SKELETON_EDITOR_PLAY,
                             .now_ms = now_ms);
        }
    }
    else if (at == TOOLBAR_STEP)
    {
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg, .control = R2D_SKELETON_EDITOR_NEXT,
                         .now_ms = now_ms);
        r2d->paused_way = (way != 0) ? way : held;
    }
    else if ((way != 0) || (held != 0))
    {
        const int turned = (way != 0) ? way : held;
        (void)EMBED_CALL(r2d_skeleton_editor.played, R2dSkeletonEditorCfg,
                         .control = (turned < 0) ? R2D_SKELETON_EDITOR_REVERSE : R2D_SKELETON_EDITOR_PLAY,
                         .now_ms = now_ms);
        r2d->paused_way = (way != 0) ? way : 0;
    }
}

int r2d_toolbar_run(const R2dCfg *args)
{
    const unsigned int at = r2d_toolbar_place(args->text);
    if (at == TOOLBAR_BUTTONS)
    {
        return 0;
    }
    if (!args->r2d->game)
    {
        toolbar_skeleton_run(args->r2d, at);
    }
    else if (at == TOOLBAR_PLAY)
    {
        EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = EMBED_NULL);
        EMBED_CALL(gameview_play.turned, GameviewPlayCfg, .name = EMBED_NULL);
    }
    else if (at == TOOLBAR_PAUSE)
    {
        EMBED_CALL(r2d_game_play.paused, R2dGameEditorCfg, .key = EMBED_NULL);
    }
    else
    {
        EMBED_CALL(r2d_game_play.stepped, R2dGameEditorCfg, .key = EMBED_NULL);
    }
    return 1;
}

void r2d_toolbar_drawn(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const WindowFrame *const frame = &r2d->frame;
    const Palette *const palette = r2d->palette;
    // a play that another control starts ends the pause, and so does the setup mode
    r2d->paused_way =
        ((r2d->shown.playing != 0) || (r2d->shown.mode != R2D_SKELETON_EDITOR_ANIMATE)) ? 0 : r2d->paused_way;
    const unsigned int radius =
        (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 4, .scale = frame->scale);
    const unsigned int icon_side = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                            .pixels = R2D_TOOLBAR_ICON, .scale = frame->scale);
    for (unsigned int at = 0u; at < TOOLBAR_BUTTONS; at += 1u)
    {
        const Rect button = r2d_toolbar_button(frame, at);
        const int off = EMBED_CALL(r2d_toolbar_off, R2dReadCfg, .r2d = r2d, .text = r2d_toolbar_entry(at)->command);
        const int lit = r2d_toolbar_lit(r2d, at);
        const int pointed = !off && (r2d->toolbar_pointed == at);
        if (lit || pointed)
        {
            // no corner's bit rounds all four
            EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = r2d->raster, .rect = button,
                       .radius = radius, .color = lit ? palette->signal : palette->top_menu_title_hover, .corners = 0u);
        }
        const RasterMask *const mask_bits =
            EMBED_CALL(window_icons.icon, IconsCfg, .name = r2d_toolbar_entry(at)->icon, .size = icon_side,
                       .stroke = ICON_STROKE * (float)icon_side / ICON_UNITS);
        if (mask_bits != EMBED_NULL)
        {
            const Color drawn = lit ? palette->well : (pointed ? palette->top_menu_bright : palette->top_menu_text);
            // the icon's side is far inside what an int represents
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = r2d->raster, .mask_bits = mask_bits,
                       .x = button.x + ((button.width - (int)icon_side) / 2),
                       .y = button.y + ((button.height - (int)icon_side) / 2), .color = off ? palette->text_3 : drawn,
                       .clip = button);
        }
    }
}

// The tools of the strip of r2d (r2d.c draws the strip). Each tool runs its command of the
// menus, as a key or the door runs it. The strip holds the tools of the editor that takes the file.
//
// For a skeleton, Setup and Animate set the mode of the editor, and the tool of the mode is lit. Dopesheet and Graph
// set the view at the foot, and the tool of that view is lit. Play starts and stops the play, and its tool is lit while
// the animation plays. Preview and Weights open and close the two floating panes of the editor. Preferences, at the
// foot of the strip, opens and closes the window of Preferences. The tool of each is lit while it is open.
//
// For a game, one tool opens and closes the light batches of the frame, and one the 2D profiler. Preferences is at the
// foot of the strip there too. Each is lit while its own is open

void r2d_tool_used(const R2dCfg *args)
{
    if (args->at == (args->r2d->game ? R2D_GAME_TOOL_PREFERENCES : R2D_TOOL_PREFERENCES))
    {
        r2d_preferences_toggled(args);
    }
    else if (!args->r2d->game)
    {
        r2d_tools_skeleton_used(args->at);
    }
    else if (args->at == R2D_GAME_TOOL_BATCHING)
    {
        EMBED_CALL(r2d_game_editor.batched, R2dGameEditorCfg, .key = EMBED_NULL);
    }
    else if (args->at == R2D_GAME_TOOL_PROFILER)
    {
        EMBED_CALL(r2d_game_editor.profiled, R2dGameEditorCfg, .key = EMBED_NULL);
    }
}

void r2d_tools_lit(const R2dCfg *args)
{
    SideMenu *const strip = &args->r2d->chrome.side_menu;
    const R2dToolsLit lit = r2d_tools_lit_of(args->r2d);
    strip->panes->collapsed = 0;
    strip->panes->displayed = lit.displayed;
    strip->panes->foot = lit.foot;
    strip->panes->right = lit.right;
    strip->window_lit = lit.window_lit;
}
