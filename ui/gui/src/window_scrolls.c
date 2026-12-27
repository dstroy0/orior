// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_scrolls.c: the scroll of the editor, and the presses and the drags of the scrollbars and of the terminal's top
// edge (window_scrolls.h)
#include "window_scrolls.h"
#include "gui_frames.h"
#include "gui_given.h"
#include "window_bars.h"
#include "window_frame.h"
#include "window_own.h"
#include "window_view_frames.h"

// a line's height and a cell's width of the editor's code, in pixels at the frame's scale, into `line_out` and
// `cell_out`
void window_scroll_units(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    *args->line_out =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = window->frame.scale);
    *args->cell_out = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .size = size);
}

// The part of the frame a scroll changes: the editor's text and gutter, its two scrollbars and the map's column
void window_scroll_damage(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const WindowFrame *const frame = &window->frame;
    const Rect area = {frame->editor.x, frame->editor.y, frame->editor.width + frame->editor_bar.width,
                       frame->editor.height + frame->editor_bar_across.height};
    EMBED_CALL(gui_redraw.damage_add, GuiRedrawCfg, .rect = area);
    EMBED_CALL(gui_redraw.damage_add, GuiRedrawCfg, .rect = frame->map);
}

// The scroll sent toward `down` and `across` pixels, with the part of the frame it changes. `on` 1 eases it there
static void window_scroll_to(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    int line = 0;
    float cell = 0.0f;
    EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
    EMBED_CALL(gui_scroll.to, GuiScrollCfg, .line = line, .cell = cell, .columns = gui_given.state()->columns,
               .on = args->on, .down = args->down, .across = args->across);
    EMBED_CALL(window_scroll_damage, GuiWindowCtx, .window_read = window);
}

// One step of the autoscroll and of the scroll at a frame. A thumb's drag puts the view at its line first. Then the
// scroll moves, and the window takes the view's frame anew where the view moved. The editor draws the part of a line
// past them
void window_scroll_step(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    int line = 0;
    float cell = 0.0f;
    EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
    if (EMBED_CALL(gui_autoscroll.step, GuiScrollCfg, .line = line, .cell = cell,
                   .columns = gui_given.state()->columns))
    {
        EMBED_CALL(window_scroll_damage, GuiWindowCtx, .window_read = window);
    }
    const char *const key = gui_frames.displayed_key();
    if (!gui_scroll.state()->moving || (key == EMBED_NULL) ||
        (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame == EMBED_NULL) || (line <= 0) || (cell <= 0.0f))
    {
        gui_scroll.stop();
        return;
    }
    if (EMBED_CALL(gui_scroll.drag_send, GuiScrollCfg, .key = key))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 0, .on = 1);
        if (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame == EMBED_NULL)
        {
            return;
        }
    }
    unsigned long long left = 0ULL;
    if (EMBED_CALL(gui_scroll.step, GuiScrollCfg, .key = key, .line = line, .cell = cell, .left_out = &left))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 0, .on = 1);
    }
    EMBED_CALL(gui_scroll.placed, GuiScrollCfg, .line = line, .cell = cell, .left = left);
    EMBED_CALL(window_scroll_damage, GuiWindowCtx, .window_read = window);
}

// The view's first line `row` put down, or `on` across its first cell column. A thumb's drag, `edited` 1, puts the view
// there at the next frame. An arrow and the track ease the scroll there
static void window_editor_bar_send(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    int line = 0;
    float cell = 0.0f;
    EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
    if (args->on)
    {
        // across the scroll counts from the grid's first cell column, and the column is where it goes
        EMBED_CALL(window_scroll_to, GuiWindowCtx, .window_read = window, .on = !args->edited,
                   .down = gui_scroll.state()->down_to, .across = (double)args->row * (double)cell);
        return;
    }
    if (args->edited)
    {
        // a thumb's drag puts the view at its line at the next frame
        EMBED_CALL(gui_scroll.dragged, GuiScrollCfg, .row = args->row);
        EMBED_CALL(window_scroll_to, GuiWindowCtx, .window_read = window, .on = 1, .down = gui_scroll.state()->down_to,
                   .across = gui_scroll.state()->across_to);
        return;
    }
    // an arrow and the track move where the scroll goes down by the lines between the top and their line
    const ViewFrame *const frame = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame;
    const double from = (frame != EMBED_NULL) ? (double)frame->top : 0.0;
    EMBED_CALL(window_scroll_to, GuiWindowCtx, .window_read = window, .on = 1,
               .down = gui_scroll.state()->down_to + (((double)args->row - from) * (double)line),
               .across = gui_scroll.state()->across_to);
}

// A press at x, y on the editor's scrollbar down, `on` 0, or across, 1. An arrow moves the view one line or one cell,
// and the track a view's length. The thumb begins a drag, kept where the press took it. It returns 1 where the press
// was on the scrollbar
int window_editor_bar_press(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    unsigned long long total = 0ULL;
    unsigned long long displayed = 0ULL;
    unsigned long long first = 0ULL;
    EMBED_CALL(window_editor_bar_numbers, GuiWindowCtx, .window_read = window, .on = args->on, .total_out = &total,
               .displayed_out = &displayed, .first_out = &first);
    const unsigned int hit =
        EMBED_CALL(window_bars.press, WindowBarsCfg, .bar = args->on ? WINDOW_BARS_ACROSS : WINDOW_BARS_DOWN,
                   .total = total, .displayed = displayed, .first = first, .x = args->x, .y = args->y);
    if (hit == SCROLLBAR_NONE)
    {
        return 0;
    }
    if (hit == SCROLLBAR_THUMB)
    {
        gui_redraw.owe();
        return 1;
    }
    const unsigned long long page = (displayed != 0ULL) ? displayed : 1ULL;
    unsigned long long moved;
    if (hit == SCROLLBAR_UP)
    {
        moved = (first > 0ULL) ? first - 1ULL : 0ULL;
    }
    else if (hit == SCROLLBAR_DOWN)
    {
        moved = first + 1ULL;
    }
    else if (hit == SCROLLBAR_ABOVE)
    {
        moved = (first > page) ? first - page : 0ULL;
    }
    else
    {
        moved = first + page;
    }
    EMBED_CALL(window_editor_bar_send, GuiWindowCtx, .window_read = window, .on = args->on, .row = moved);
    return 1;
}

// the thumb of the scrollbar a press took dragged to x, y, the view's first line or cell column where it puts it
void window_editor_bar_drag(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const int across = window_bars.dragged() == WINDOW_BARS_ACROSS;
    unsigned long long total = 0ULL;
    unsigned long long displayed = 0ULL;
    unsigned long long first = 0ULL;
    EMBED_CALL(window_editor_bar_numbers, GuiWindowCtx, .window_read = window, .on = across, .total_out = &total,
               .displayed_out = &displayed, .first_out = &first);
    unsigned long long wanted = first;
    EMBED_CALL(window_bars.drag, WindowBarsCfg, .total = total, .displayed = displayed, .x = args->x, .y = args->y,
               .first_out = &wanted);
    if (wanted != first)
    {
        EMBED_CALL(window_editor_bar_send, GuiWindowCtx, .window_read = window, .on = across, .row = wanted,
                   .edited = 1);
    }
}

// A press at x, y on the tabs row's scrollbar. An arrow moves the row by GUI_TABS_STEP pixels, the track by the row's
// width, and the thumb begins a drag. It returns 1 where the press was on the scrollbar
int window_tabs_bar_press(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    unsigned long long whole = 0ULL;
    unsigned long long width = 0ULL;
    unsigned long long left = 0ULL;
    EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = window, .total_out = &whole,
               .displayed_out = &width, .first_out = &left);
    if (window->frame.tabs_share < FIXED_ONE)
    {
        return 0;
    }
    const unsigned int hit = EMBED_CALL(window_bars.press, WindowBarsCfg, .bar = WINDOW_BARS_TABS, .total = whole,
                                        .displayed = width, .first = left, .x = args->x, .y = args->y);
    if (hit == SCROLLBAR_NONE)
    {
        return 0;
    }
    if (hit == SCROLLBAR_THUMB)
    {
        gui_redraw.owe();
        return 1;
    }
    const long long step =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_TABS_STEP, .scale = window->frame.scale);
    // the row's width is pixels on the screen, and it fits in a long long
    const long long page = (long long)width;
    const long long from = (long long)left;
    const long long moved = (hit == SCROLLBAR_UP)      ? from - step
                            : (hit == SCROLLBAR_DOWN)  ? from + step
                            : (hit == SCROLLBAR_ABOVE) ? from - page
                                                       : from + page;
    EMBED_CALL(window_own_tabs_slide, GuiWindowCtx, .pixels = moved);
    return 1;
}

// the tabs row's thumb dragged to x, the row moved to show the side_menu where the thumb puts it
void window_tabs_bar_drag(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    unsigned long long whole = 0ULL;
    unsigned long long width = 0ULL;
    unsigned long long left = 0ULL;
    EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = window, .total_out = &whole,
               .displayed_out = &width, .first_out = &left);
    unsigned long long wanted = left;
    EMBED_CALL(window_bars.drag, WindowBarsCfg, .total = whole, .displayed = width, .x = args->x, .y = args->y,
               .first_out = &wanted);
    // the side_menu is pixels on the screen, and the place fits in a long long
    EMBED_CALL(window_own_tabs_slide, GuiWindowCtx, .pixels = (long long)wanted);
}

// The terminal's height for its top edge dragged to y, in the page's pixels. It stays between its least and its max
// as the frame lays it out, and goes to the terminal where it moved
void window_terminal_drag(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const WindowFrame *const frame = &window->frame;
    const int foot = frame->terminal.y + frame->terminal.height;
    const int scale = (frame->scale > 0) ? frame->scale : SCALE_ONE;
    // a height in the frame's pixels comes back to the page's at the scale
    const int asked = ((foot - args->y) * SCALE_ONE) / scale;
    // the window's height in the page's pixels, of which the panel takes no more than its share and what leaves the
    // views their least
    const int window_height = ((int)frame->height * SCALE_ONE) / scale;
    const int share = (window_height * TERMINAL_MAX_PERCENT) / 100;
    const int leaves = window_height - TERMINAL_SHELL_MIN;
    const int max = (share < leaves) ? share : leaves;
    const int bounded = (asked < max) ? asked : max;
    const int height = (bounded > TERMINAL_MIN) ? bounded : TERMINAL_MIN;
    // the height is not negative
    if (EMBED_CALL(gui_press.height, GuiPressCfg, .height = (unsigned int)height))
    {
        terminal_tabs_height(&(TerminalTabsCfg){.height = (unsigned int)height});
        EMBED_CALL(window_own_terminal, GuiWindowCtx);
    }
}
