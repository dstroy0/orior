// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_toolbar.c: the toolbar of r2d, a row under the titles of the bar. Play, Pause and Step stand at its middle, as in
// the Unity editor. The row is that of the reader's toolbar of tab, and the shape copies its drawing
// (ui/gui/src/reader_bar.c).
//
// Each button runs its command of the menus. Play and Pause are lit while they are on, and a button of no use now shows
// faded. A game plays its world, and a skeleton plays its animation. A pause of a skeleton keeps the way that the
// animation went, and the pause taken off goes on that way
#include "../../includes/window/icons.h"
#include "../gui/src/reader_bar.h"
#include "r2d.h"
#include "view/gameview_play.h"

// the buttons, from the left
#define TOOLBAR_PLAY 0u
#define TOOLBAR_PAUSE 1u
#define TOOLBAR_STEP 2u
#define TOOLBAR_BUTTONS 3u

// a button: its command, the message of its label, and its icon
typedef struct
{
    const char *command;
    const char *label;
    const char *icon;
} ToolbarButton;

static const ToolbarButton s_buttons[TOOLBAR_BUTTONS] = {
    {"r2d-play", "menu.edit.r2d-play", "play"},
    {"r2d-pause", "menu.edit.r2d-pause", "pause"},
    {"r2d-step", "menu.edit.r2d-step", "last"},
};

// the place of the button whose command is `command`, TOOLBAR_BUTTONS where none has it
static unsigned int toolbar_place(const char *command)
{
    unsigned int at = 0u;
    while ((at < TOOLBAR_BUTTONS) && !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_buttons[at].command,
                                                 .other = command, .cap = LABEL_MAX_LEN))
    {
        at += 1u;
    }
    return at;
}

// the rectangle of the button `at`. The three stand side by side at the middle of the window
static Rect toolbar_button(const WindowFrame *frame, unsigned int at)
{
    const int side =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_READER_BAR_BUTTON, .scale = frame->scale);
    const int gap =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_READER_BAR_GAP, .scale = frame->scale);
    const int buttons = (int)TOOLBAR_BUTTONS;
    const int start = ((int)frame->width - (buttons * side) - ((buttons - 1) * gap)) / 2;
    // a place among the buttons is far inside what an int represents
    return (Rect){start + ((int)at * (side + gap)), frame->reader_bar.y + ((frame->reader_bar.height - side) / 2), side,
                  side};
}

// 1 where the button `at` is on: the play, or the pause
static int toolbar_lit(const R2d *r2d, unsigned int at)
{
    if (r2d->game)
    {
        return ((at == TOOLBAR_PLAY) && EMBED_CALL(r2d_game_play.playing, R2dGameEditorCfg, .key = NULL)) ||
               ((at == TOOLBAR_PAUSE) && EMBED_CALL(r2d_game_play.pausing, R2dGameEditorCfg, .key = NULL));
    }
    const int paused = r2d->paused_way != 0;
    return ((at == TOOLBAR_PLAY) && (paused || (r2d->shown.playing != 0))) || ((at == TOOLBAR_PAUSE) && paused);
}

int r2d_toolbar_off(const R2dCfg *args)
{
    const R2d *const r2d = args->r2d;
    const unsigned int at = toolbar_place(args->text);
    if (at == TOOLBAR_BUTTONS)
    {
        const int gamed =
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->text, .other = R2D_COMMAND_GAME, .cap = LABEL_MAX_LEN);
        return (gamed && !r2d->game) || r2d_tool_foreign(args);
    }
    if (r2d->game)
    {
        // the pause of a game goes on before its play too, and the play then begins with the pause
        return (at == TOOLBAR_STEP) && !toolbar_lit(r2d, TOOLBAR_PLAY);
    }
    const int animate = r2d->shown.mode == R2D_SKELETON_EDITOR_ANIMATE;
    return ((at == TOOLBAR_PAUSE) && !toolbar_lit(r2d, TOOLBAR_PLAY)) || ((at == TOOLBAR_STEP) && !animate);
}

// the button at the place of `input`, TOOLBAR_BUTTONS where none is
static unsigned int toolbar_hit(const R2d *r2d, const Input *input)
{
    unsigned int at = 0u;
    while ((at < TOOLBAR_BUTTONS) && !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                                                 .rect = toolbar_button(&r2d->frame, at), .x = input->x, .y = input->y))
    {
        at += 1u;
    }
    return at;
}

int r2d_toolbar_holds(const R2dCfg *args)
{
    return toolbar_hit(args->r2d, args->input) < TOOLBAR_BUTTONS;
}

int r2d_toolbar_pressed(const R2dCfg *args)
{
    const unsigned int at = toolbar_hit(args->r2d, args->input);
    if ((at == TOOLBAR_BUTTONS) || (args->input->button != BUTTON_LEFT))
    {
        return at < TOOLBAR_BUTTONS;
    }
    if (!EMBED_CALL(r2d_toolbar_off, R2dCfg, .r2d = args->r2d, .text = s_buttons[at].command))
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = args->r2d, .text = s_buttons[at].command, .asking = 1);
    }
    return 1;
}

void r2d_toolbar_moved(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const unsigned int at = (args->input != NULL) ? toolbar_hit(r2d, args->input) : TOOLBAR_BUTTONS;
    r2d->owed = (at != r2d->toolbar_pointed) || r2d->owed;
    r2d->toolbar_pointed = at;
}

const char *r2d_toolbar_tip(const R2dCfg *args)
{
    const unsigned int at = toolbar_hit(args->r2d, args->input);
    if (at == TOOLBAR_BUTTONS)
    {
        return NULL;
    }
    *args->rects_out = toolbar_button(&args->r2d->frame, at);
    *args->command_out = s_buttons[at].command;
    return command_line_message(s_buttons[at].label);
}

// The Play, the Pause or the Step of the animation of a skeleton. The foot shows in animate mode alone, and thus a play
// puts the editor in that mode
static void toolbar_skeleton_run(R2d *r2d, unsigned int at)
{
    const unsigned long long now_ms = clock_milliseconds();
    // two commands can come between two frames, and thus the code reads the state of the editor here again
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .key = NULL, .shown_out = &r2d->shown);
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
    const unsigned int at = toolbar_place(args->text);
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
        EMBED_CALL(r2d_game_play.played, R2dGameEditorCfg, .key = NULL);
        EMBED_CALL(gameview_play.turned, GameviewPlayCfg, .name = NULL);
    }
    else if (at == TOOLBAR_PAUSE)
    {
        EMBED_CALL(r2d_game_play.paused, R2dGameEditorCfg, .key = NULL);
    }
    else
    {
        EMBED_CALL(r2d_game_play.stepped, R2dGameEditorCfg, .key = NULL);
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
                                                            .pixels = GUI_READER_BAR_ICON, .scale = frame->scale);
    for (unsigned int at = 0u; at < TOOLBAR_BUTTONS; at += 1u)
    {
        const Rect button = toolbar_button(frame, at);
        const int off = EMBED_CALL(r2d_toolbar_off, R2dCfg, .r2d = r2d, .text = s_buttons[at].command);
        const int lit = toolbar_lit(r2d, at);
        const int pointed = !off && (r2d->toolbar_pointed == at);
        if (lit || pointed)
        {
            // no corner's bit rounds all four
            EMBED_CALL(raster_rect_color.round, RasterRectColorCfg, .raster = r2d->raster, .rect = button,
                       .radius = radius, .color = lit ? palette->signal : palette->top_menu_title_hover, .corners = 0u);
        }
        const RasterMask *const mask_bits =
            EMBED_CALL(window_icons.icon, IconsCfg, .icons = &r2d->icons, .name = s_buttons[at].icon, .size = icon_side,
                       .stroke = ICON_STROKE * (float)icon_side / ICON_UNITS);
        if (mask_bits != NULL)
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
