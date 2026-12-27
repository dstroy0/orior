// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_view_frames.c: the frames of the views on display, taken anew as a view, its size or its colors move
// (window_view_frames.h)
#include "window_view_frames.h"
#include "gui_chrome.h"
#include "gui_frames.h"
#include "gui_given.h"
#include "gui_palette.h"
#include "window_floated.h"
#include "window_frame.h"
#include "window_own.h"
#include "window_pane_events.h"
#include "window_scrolls.h"

EMBED_INLINE unsigned int window_columns(const GuiWindowCtx *args)
{
    const unsigned int size = (unsigned int)EMBED_CALL(
        window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_SIZE, .scale = args->window_read->frame.scale);
    const float cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .size = size);
    const int gutter = EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg, .cell = cell,
                                  .scale = args->window_read->frame.scale);
    const float pixel_width = (float)(args->window_read->frame.editor.width - gutter);
    // the count takes in columns only where there is capacity for them
    return ((cell > 0.0f) && (pixel_width > 0.0f)) ? (unsigned int)(pixel_width / cell) : 0u;
}

// The terminal read again of its tabs: the panel and its panes. Then each pane's frame of its tab's text and the table
// of its runs' tokens, taken anew in place of those it gave back
void window_terminal_take(const GuiWindowCtx *args)
{
    GuiTerminal terminal = *gui_terminal.state();
    terminal.panel = terminal_tabs_panel();
    for (unsigned int view = 0u; view < 2u; view += 1u)
    {
        const int displayed = terminal_tabs_view(&(TerminalTabsCfg){.view = view, .out = &terminal.view[view]});
        const char *const key = displayed ? terminal.view[view].key : EMBED_NULL;
        terminal.framed[view] = (key != EMBED_NULL) && (view_frame_build(&(ViewAtCfg){.key = key}) != 0ULL);
    }
    EMBED_CALL(gui_terminal.set, GuiTerminalCfg, .terminal_read = &terminal);
    EMBED_CALL(gui_frames.terminal, GuiFramesCfg, .at = 0u);
    EMBED_CALL(gui_frames.terminal, GuiFramesCfg, .at = 1u);
    gui_redraw.owe();
}

// The columns and rows of each of the terminal's screens on display go to its tabs, where they moved. A screen that
// comes back on display passes them again as it shows
static void window_terminal_resize(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    int sized = 0;
    // the floated terminal's screens are in its own window's frame
    const WindowFrame *const frame = window_floated_terminal() ? &gui_floated.state()->frame : &window->frame;
    for (unsigned int view = 0u; view < 2u; view += 1u)
    {
        unsigned int columns = 0u;
        unsigned int rows = 0u;
        const int displayed = EMBED_CALL(gui_terminal.size, GuiTerminalCfg, .frame = frame, .view = view,
                                         .columns = &columns, .rows = &rows);
        // Explicit cast takes the screen 0 or 1 as the view of the call
        const int moved =
            EMBED_CALL(gui_given.terminal, GuiGivenCfg, .view = (int)view, .columns = columns, .rows = rows);
        if (displayed && moved)
        {
            terminal_tabs_size(&(TerminalTabsCfg){.view = view, .columns = columns, .rows = rows});
            sized = 1;
        }
    }
    if (sized)
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window);
    }
}

// The lines of the map beside the view, taken of the view where they moved. The map's column is whole, away or on
// display, and the window takes the lines either way. A map that comes back draws at once
void window_map_span(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    if ((EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame == EMBED_NULL) ||
        (window->frame.map_whole.height <= 0))
    {
        return;
    }
    EMBED_CALL(gui_minimap_position.place, GuiMinimapPositionCfg, .place = window->frame.map_whole,
               .clip = window->frame.map, .scale = window->frame.scale,
               .on_screen = EMBED_CALL(window_on_screen, GuiWindowCtx, .window_read = window));
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    if (!EMBED_CALL(gui_minimap_first.span, GuiMinimapFirstCfg, .first = &first, .last = &last) ||
        !EMBED_CALL(gui_given.map, GuiGivenCfg, .first = first, .last = last))
    {
        return;
    }
    const char *const key = gui_frames.displayed_key();
    const int placed = (key != EMBED_NULL) && view_map_place(&(ViewMapCfg){.key = key, .first = first, .last = last});
    if (!placed)
    {
        view_map_release(&(ViewMapCfg){.key = EMBED_NULL});
    }
    EMBED_CALL(gui_minimap.lines_set, GuiMinimapCfg, .lines = placed);
    // the map's column alone draws again, as a change of the frame, and not a whole frame
    EMBED_CALL(gui_redraw.damage_add, GuiRedrawCfg, .rect = window->frame.map);
}

// The view of the second split takes the split's rows and columns where they moved, or where another view went
// there. A view in both splits keeps the size of the editor. Then the view builds its frame, and the window reads the
// frame and the names of its colors
static void window_beside_take(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const char *const shown = gui_frames.displayed_key();
    char displayed_key[NAME_MAX_LEN];
    displayed_key[0] = '\0';
    if (shown != EMBED_NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = displayed_key,
                                .src = shown,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = shown, .cap = NAME_MAX_LEN - 1u}) + 1u});
    }
    const char *const key = (window->frame.split.width > 0) ? gui_frames.beside_key() : EMBED_NULL;
    if (key == EMBED_NULL)
    {
        (void)EMBED_CALL(gui_given.beside, GuiGivenCfg, .view = -1);
        EMBED_CALL(gui_frames.beside, GuiFramesCfg, .split = window->frame.split.width > 0);
        return;
    }
    const int own = !cellul.eq(&(CatenaFinitaCfg){.src = key, .other = displayed_key, .cap = NAME_MAX_LEN});
    const int line_height =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = window->frame.scale);
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = window->frame.scale);
    const float cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .size = size);
    const int gutter = EMBED_CALL(gui_editor_position_cell.gutter, GuiEditorPositionCellCfg, .split = GUI_EDITOR_SECOND,
                                  .cell = cell, .scale = window->frame.scale);
    const int rows = (line_height > 0) ? (window->frame.split.height / line_height) : 0;
    const float across = (float)(window->frame.split.width - gutter);
    // each count takes in rows and columns only where there is room for them
    const unsigned int row_count = (rows > 0) ? (unsigned int)rows : 0u;
    const unsigned int column_count = ((cell > 0.0f) && (across > 0.0f)) ? (unsigned int)(across / cell) : 0u;
    if (EMBED_CALL(gui_given.beside, GuiGivenCfg, .view = own ? view_beside() : -1, .rows = row_count,
                   .columns = column_count))
    {
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        const ViewInput sized = {.type = VIEW_SIZE, .rows = row_count, .columns = column_count};
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &sized, .err_msg = &err_msg);
    }
    if (own)
    {
        (void)view_frame_build(&(ViewAtCfg){.key = key});
    }
    EMBED_CALL(gui_frames.beside, GuiFramesCfg, .split = window->frame.split.width > 0);
    EMBED_CALL(gui_editor_set.names, GuiEditorSetCfg, .split = GUI_EDITOR_SECOND, .key = key);
    // The second split shows spaces, a block selection and the colors of pairs as the editor shows them. The
    // formatter's line width is the width of the file on display, and it shows only where the two splits show that
    // file
    EMBED_CALL(gui_editor_set.shown_as, GuiEditorSetCfg, .on = !own);
}

// The displayed view's frame and map taken anew in place of those it gave back, and its names table's count read.
// Then the displayed pane's data where the view's change reaches it. `edited` is 1 where the text changed, which the
// map's lines show no more. A take where the view only scrolled, `on` 1, marks the scroll's part of the frame changed.
// Any other take owes a frame whole
void window_view_take(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const char *const key = gui_frames.displayed_key();
    EMBED_CALL(gui_palette.tokens_load, GuiPaletteCfg, .key = key);
    const int displayed = editor_view_displayed();
    // the rest auto save waits out starts at an edit of the text; a view that only scrolled or colored retains its text
    if (args->edited && !args->on)
    {
        cli_save_commands_edited(clock_milliseconds());
    }
    // A view that only scrolled keeps its text, its cursor and its file. The panes, the changes against the last
    // commit and the crumbs stay as the last read left them. `on` 1 says the view only scrolled. A view that kept its
    // text and its file keeps its changes against the last commit, and the pane read leaves them as they are
    const int another = EMBED_CALL(gui_given.view, GuiGivenCfg, .view = displayed);
    if (!args->on || another)
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window_read = window_own_read(), .event = GUI_PANE_VIEW,
                   .on = !args->edited && !another);
    }
    if (another)
    {
        // another file displayed: the map is anew beside it, at the editor's size
        // the scroll takes the place the other file's view is at
        gui_scroll.stale();
        EMBED_CALL(gui_minimap.clear, GuiMinimapCfg);
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        const ViewInput sized = {
            .type = VIEW_SIZE, .rows = gui_given.state()->rows, .columns = gui_given.state()->columns};
        if (key != EMBED_NULL)
        {
            (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &sized, .err_msg = &err_msg);
        }
    }
    if (key != EMBED_NULL)
    {
        (void)view_frame_build(&(ViewAtCfg){.key = key});
    }
    gui_frames.editor();
    // The names and the map's colors move only as the text's colors move. The window reads them again where the text
    // or its colors serial moved since the last read. They stay as they are where only the frame moved
    const ViewFrame *const frame = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame;
    const int recolored = EMBED_CALL(gui_given.colors, GuiGivenCfg, .key = (frame != EMBED_NULL) ? key : EMBED_NULL,
                                     .serial = (frame != EMBED_NULL) ? frame->colors_serial : 0u);
    if (recolored)
    {
        EMBED_CALL(gui_editor_set.names, GuiEditorSetCfg, .key = key);
    }
    if (args->edited || recolored || !EMBED_CALL(gui_minimap.state, GuiMinimapCfg)->lines || (key == EMBED_NULL))
    {
        // the map goes again into the cell the view keeps, and the cell goes back only where no text shows
        const int placed = (key != EMBED_NULL) && gui_given.state()->map &&
                           view_map_place(&(ViewMapCfg){
                               .key = key, .first = gui_given.state()->map_first, .last = gui_given.state()->map_last});
        if (!placed)
        {
            view_map_release(&(ViewMapCfg){.key = EMBED_NULL});
        }
        EMBED_CALL(gui_minimap.lines_set, GuiMinimapCfg, .lines = placed);
    }
    // the map's lines follow the view: a frame that moved the map's first row takes the lines it now is for
    EMBED_CALL(window_map_span, GuiWindowCtx, .window_read = window);
    int line = 0;
    float cell = 0.0f;
    EMBED_CALL(window_scroll_units, GuiWindowCtx, .window_read = window, .line_out = &line, .cell_out = &cell);
    EMBED_CALL(gui_scroll.adopt, GuiScrollCfg, .line = line, .cell = cell);
    // Every frame the view answers shows the caret through the input rest. Its blink begins after the rest, and the
    // caret stays on display while the keys go.
    gui_caret.rest();
    // The second split reads its view again, and a scroll draws it again, for a view that both splits show scrolls
    // in both
    EMBED_CALL(window_beside_take, GuiWindowCtx, .window_read = window);
    if (args->on)
    {
        EMBED_CALL(window_scroll_damage, GuiWindowCtx, .window_read = window);
        EMBED_CALL(gui_redraw.damage_add, GuiRedrawCfg, .rect = window->frame.split);
    }
    else
    {
        gui_redraw.owe();
    }
}

// The editor's size goes to the view displayed, and the count of titles the bar shows goes to the menus, where either
// moved. Then the sizes of the terminal's screens
void window_view_resize(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    EMBED_CALL(window_terminal_resize, GuiWindowCtx, .window_read = window);
    const unsigned int rows = EMBED_CALL(window_rows, GuiWindowCtx, .window_read = window);
    const unsigned int columns = window_columns(args);
    const unsigned int titles = menu_titles();
    const unsigned int displayed =
        (gui_chrome_menubar.state()->folded_from < titles) ? gui_chrome_menubar.state()->folded_from : titles;
    const unsigned int folded = gui_chrome_menubar.state()->folded_from < titles;
    menus_bar(&(MenusCfg){.displayed = displayed, .folded = (int)folded});
    if (!EMBED_CALL(gui_given.size, GuiGivenCfg, .rows = rows, .columns = columns))
    {
        return;
    }
    const char *const key = gui_frames.displayed_key();
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const ViewInput sized = {.type = VIEW_SIZE, .rows = rows, .columns = columns};
    if ((key != EMBED_NULL) &&
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = &sized, .err_msg = &err_msg))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window, .edited = 0, .on = 1);
    }
}
