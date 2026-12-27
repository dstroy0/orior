// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_floated_input.c: the size, the close and the inputs of the floated window (window_floated_input.h)
#include "window_floated_input.h"
#include "floated_raster.h"
#include "gui_work.h"
#include "window_commands.h"
#include "window_file_opens.h"
#include "window_floated.h"
#include "window_hits.h"
#include "window_own.h"
#include "window_settings.h"
#include "window_view_frames.h"

// The floated tool's system window on the view's thread. View, Open Tool Window in a Window, moves
// one tool's pane out of the main window into a window of its own. The pane keeps its state, and draws through its
// table into this window's raster. Each input goes to the pane as the main window sends it to the side's pane.
//
// A row that opens a file opens it in the main window. The close mark or the system's close puts the tool back in the
// main window. The view opens and closes the system window as the tool floats and goes back (thread.c)

// The floated window's frame made again, as its size, its scale or its tool changes. The terminal's screens pass their
// columns and rows on where the frame moved them
static void window_floated_layout(const GuiWindowCtx *args)
{
    EMBED_CALL(gui_floated.layout, GuiFloatedCfg, .part = 1);
    if (window_floated_terminal())
    {
        EMBED_CALL(window_own_terminal, GuiWindowCtx);
    }
}

// the tool `at` in a window of its own, or none where `at` is cli_view_tools_count
static void window_floated_set(const GuiWindowCtx *args)
{
    EMBED_CALL(cli_view_panes_table.float_tool, CliViewPanesCfg, .at = args->at);
    window_own_panes_follow();
}

void window_floated_resize(const GuiWindowWidthCfg *args)
{
    const unsigned int width = args->width;
    const unsigned int height = args->height;
    // the zoom of the main window over the scale that the system draws this window at
    const int system = (args->window->system_scale > 0) ? args->window->system_scale : SCALE_ONE;
    EMBED_CALL(gui_floated.size, GuiFloatedCfg, .width = width, .height = height,
               .scale = (args->system_scale * args->window->frame.scale) / system);
    gui_floated.owe();
    EMBED_CALL(window_floated_layout, GuiWindowCtx);
    (void)EMBED_CALL(gui_floated_raster.fit, FloatedRasterCfg, .width = width, .height = height,
                     .width_max = args->window->display_width, .height_max = args->window->display_height);
}

void window_floated_close(void)
{
    EMBED_CALL(window_floated_set, GuiWindowCtx, .at = cli_view_tools_count);
}

// The terminal's place under the pointer, with a drag's choice in the screen that the drag began in. `on` is 1 for the
// release that ends the drag. The terminal reads again where its choice moved
EMBED_INLINE void window_floated_terminal_pointed(const GuiWindowCtx *args)
{
    unsigned long long row = 0ULL;
    unsigned long long column = 0ULL;
    const unsigned int view = gui_floated.state()->dragged - 1u;
    (void)EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .frame = &gui_floated.state()->frame, .view = view,
                     .x = args->x, .y = args->y, .row = &row, .column = &column);
    const TerminalTabsPressCfg pointed = {TERMINAL_HIT_PANE, view, row, column, 1u, 0, args->on};
    if (terminal_tabs_pointer(&pointed))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window_own_read());
    }
}

static void window_floated_move(const InputHandlerCfg *args)
{
    if (gui_floated.state()->dragged != 0u)
    {
        EMBED_CALL(window_floated_terminal_pointed, GuiWindowCtx, .x = args->input->x, .y = args->input->y, .on = 0);
    }
    (void)EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = window_floated_table(),
                     .pane_number = window_floated_pane_number(), .frame = &gui_floated.state()->frame,
                     .x = args->input->x, .y = args->input->y);
    // the close mark brightens and dims as the pointer comes and goes
    gui_floated.owe();
}

// the release of the left button that ends a drag in a terminal's screen
static void window_floated_release(const InputHandlerCfg *args)
{
    if ((gui_floated.state()->dragged != 0u) && (args->input->button != BUTTON_RIGHT))
    {
        EMBED_CALL(window_floated_terminal_pointed, GuiWindowCtx, .x = args->input->x, .y = args->input->y, .on = 1);
        EMBED_CALL(gui_floated.drag, GuiFloatedCfg, .dragged = 0u);
    }
}

// A press on the terminal is the terminal's: a tab, its close, a new tab, a split, or a screen, which takes the keys. A
// press on a screen begins a drag of its choice
EMBED_INLINE void window_floated_terminal_press(const GuiWindowCtx *args)
{
    GuiWindowHit hit = {WINDOW_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    hit.hit = EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .frame = &gui_floated.state()->frame, .x = args->x,
                         .y = args->y, .index = &hit.index, .row = &hit.row, .column = &hit.column);
    const unsigned int terminal_hit = EMBED_CALL(window_terminal_hit, GuiWindowCtx, .hit = &hit);
    if (terminal_hit == 0u)
    {
        return;
    }
    const TerminalTabsPressCfg pressed = {terminal_hit, hit.index, hit.row, hit.column, 1u, 0, 0};
    terminal_tabs_press(&pressed);
    (void)terminal_tabs_keys_follow(&(TerminalTabsPressCfg){.hit = terminal_hit, .index = hit.index});
    EMBED_CALL(gui_floated.drag, GuiFloatedCfg, .dragged = (hit.hit == GUI_HIT_TERMINAL) ? (hit.index + 1u) : 0u);
    EMBED_CALL(window_own_terminal, GuiWindowCtx);
}

// A press of the left button: on the close mark the tool goes back to the main window. On the pane's head it runs the
// head's action, and on a row it presses the row. A row that opens a file opens it in the main window
static void window_floated_press(const InputHandlerCfg *args)
{
    const GuiPaneTable *const table = window_floated_table();
    const int terminal = window_floated_terminal();
    if ((args->input->button != BUTTON_LEFT) ||
        ((table == EMBED_NULL) && !terminal && (cli_view_panes()->part == CLI_VIEW_FLOATED_TOOL)))
    {
        return;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window_floated_close_rect(),
                   .x = args->input->x, .y = args->input->y))
    {
        EMBED_CALL(window_floated_set, GuiWindowCtx, .at = cli_view_tools_count);
        return;
    }
    gui_floated.owe();
    if (terminal)
    {
        EMBED_CALL(window_floated_terminal_press, GuiWindowCtx, .x = args->input->x, .y = args->input->y);
        return;
    }
    const WindowFrame *const frame = &gui_floated.state()->frame;
    const unsigned int pane_number = window_floated_pane_number();
    // a press anywhere first takes the keys from the pane's field, and a press on the field gives them back
    EMBED_CALL(gui_pane_record.keys_set, GuiPaneCfg, .pane_number = pane_number, .keys_on = 0);
    const unsigned int action = EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_number = pane_number,
                                           .frame = frame, .x = args->input->x, .y = args->input->y);
    gui_redraw.owe();
    if (action != 0u)
    {
        EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane_number = pane_number, .which = action,
                   .root = command_line_root(), .save_all = window_own_save_all, .file_reread = window_file_reread,
                   .command_run = window_pane_command);
        return;
    }
    unsigned int row = 0u;
    if (!EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_number = pane_number, .frame = frame,
                    .x = args->input->x, .y = args->input->y, .row_pointer = &row))
    {
        return;
    }
    GuiPaneOpen open = {EMBED_NULL, {0ULL, 0ULL}, 0, 0};
    if (EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = row, .frame = frame, .pane_number = pane_number,
                   .x = args->input->x, .y = args->input->y, .root = command_line_root(), .open_out = &open))
    {
        EMBED_CALL(window_pane_opened, GuiWindowCtx, .window_read = window_own_read(), .open = &open);
    }
}

// the wheel over a terminal's screen scrolls it, and over the pane it scrolls the pane's rows
static void window_floated_wheel(const InputHandlerCfg *args)
{
    unsigned int view = 0u;
    if (window_floated_terminal() &&
        (EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .frame = &gui_floated.state()->frame, .x = args->input->x,
                    .y = args->input->y, .index = &view) == GUI_HIT_TERMINAL))
    {
        terminal_tabs_wheel(&(TerminalTabsCfg){.view = view, .notches = args->input->rows});
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window_own_read());
        return;
    }
    if (EMBED_CALL(gui_pane.wheel, GuiPaneCfg, .table = window_floated_table(),
                   .pane_number = window_floated_pane_number(), .frame = &gui_floated.state()->frame,
                   .rows = args->input->rows))
    {
        gui_floated.owe();
    }
}

// the terminal takes the key while it has the keys, and else the pane's field while it has them
static void window_floated_key(const InputHandlerCfg *args)
{
    const char *terminal_command = EMBED_NULL;
    const int terminal = window_floated_terminal();
    if (terminal && terminal_tabs_key(&(TerminalTabsCfg){.name = args->input->name, .command_out = &terminal_command}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window_own_read());
        return;
    }
    // a key of a command of the panel's menu runs that command as the window runs any command
    if (terminal_command != EMBED_NULL)
    {
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window_read = window_own_read(), .name = terminal_command);
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window_own_read());
        return;
    }
    if (EMBED_CALL(gui_pane.key, GuiPaneCfg, .table = window_floated_table(),
                   .pane_number = window_floated_pane_number(), .name = args->input->name, .root = command_line_root(),
                   .save_all = window_own_save_all, .command_run = window_pane_command))
    {
        gui_floated.owe();
    }
}

// the terminal takes the text while it has the keys, and else the pane's field while it has them
static void window_floated_text(const InputHandlerCfg *args)
{
    if (window_floated_terminal() &&
        terminal_tabs_text(&(TerminalTabsCfg){.bytes = args->input->text, .length = args->input->size}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window_read = window_own_read());
        return;
    }
    if (EMBED_CALL(gui_pane.text, GuiPaneCfg, .table = window_floated_table(),
                   .pane_number = window_floated_pane_number(), .text = args->input->text, .length = args->input->size,
                   .root = command_line_root()))
    {
        gui_floated.owe();
    }
}

// the pointer gone off the window: no row is under it, and the close mark dims
static void window_floated_leave(const InputHandlerCfg *args)
{
    const unsigned int pane_number = window_floated_pane_number();
    EMBED_CALL(gui_pane_record.pointed_set, GuiPaneCfg, .pane_number = pane_number, .pointed_row = GUI_PANE_NONE);
    gui_floated.owe();
}

static void window_floated_focus(const InputHandlerCfg *args)
{
    gui_floated.owe();
}

static void window_floated_blur(const InputHandlerCfg *args)
{
    gui_floated.owe();
}

static const InputHandlers s_floated_handlers = {{[INPUT_MOVED] = window_floated_move,
                                                  [INPUT_DOWN] = window_floated_press,
                                                  [INPUT_UP] = window_floated_release,
                                                  [INPUT_WHEEL] = window_floated_wheel,
                                                  [INPUT_KEY] = window_floated_key,
                                                  [INPUT_TEXT] = window_floated_text,
                                                  [INPUT_LEFT] = window_floated_leave,
                                                  [INPUT_FOCUS] = window_floated_focus,
                                                  [INPUT_BLUR] = window_floated_blur}};

// The view over the editor or the preview in the floated window, as View, Float names it. The
// main window then shows the text, or the editor with no preview beside it. The floated window draws the view or the
// preview in its client under its title row, which names the tab on display.
//
// The view stays the one view of the work host. Each view that opens over the editor opens in the floated window
// while the view floats. Each input goes to the view or to the preview as the main window sends it to them. A key or
// typed text that the view passes goes on to the main window. Thus undo and the keys of the text work there. The
// close mark or the system's close puts the view or the preview back in the main window (gui_work.h)

// The answer of the view to an input. Where the view moved the cursor of the tab's view, or changed its text, the
// window takes the tab's view anew
EMBED_INLINE void window_floated_part_answered(const GuiWindowCtx *args)
{
    if ((args->at == WORK_CURSOR) || (args->at == WORK_EDITED))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = args->at == WORK_EDITED);
    }
    gui_redraw.owe();
    gui_floated.owe();
}

// a move of the pointer while a press on the view holds goes to the view
static void window_floated_part_move(const InputHandlerCfg *args)
{
    if ((gui_floated.state()->dragged != 0u) && (cli_view_panes()->part == CLI_VIEW_FLOATED_WORK))
    {
        EMBED_CALL(window_floated_part_answered, GuiWindowCtx,
                   .at = EMBED_CALL(window_work.moved, WorkCfg, .work = gui_work.view(),
                                    .frame = &gui_floated.state()->frame, .x = args->input->x, .y = args->input->y,
                                    .mods = args->input->mods));
    }
    // the close mark brightens and dims as the pointer comes and goes
    gui_floated.owe();
}

// a press on the preview opens a link as the main window opens it
EMBED_INLINE void window_floated_preview_press(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &gui_floated.state()->frame;
    CliPreviewOpen open;
    const unsigned int target =
        EMBED_CALL(gui_preview.press, GuiPreviewCfg, .frame = frame, .x = args->x, .y = args->y, .open_out = &open);
    if (target == CLI_PREVIEW_OPEN_FILE)
    {
        const Position place = {open.line, 0ULL};
        EMBED_CALL(window_file_open, GuiWindowCtx, .window_read = window_own_read(), .name = open.path,
                   .place = open.placed ? &place : EMBED_NULL);
    }
    else if (target == CLI_PREVIEW_OPEN_PLACE)
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 0);
    }
    gui_redraw.owe();
    gui_floated.owe();
}

// A press of the right button on the view, where the view takes it, holds the view until the release of the right
// button. Each move goes to the view
EMBED_INLINE void window_floated_part_right_press(const GuiWindowCtx *args)
{
    const unsigned int index =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = gui_work.view(), .frame = &gui_floated.state()->frame,
                   .x = args->input->x, .y = args->input->y);
    const unsigned int answer =
        EMBED_CALL(window_work.right_press, WorkCfg, .work = gui_work.view(), .frame = &gui_floated.state()->frame,
                   .index = index, .x = args->input->x, .y = args->input->y, .mods = args->input->mods, .clicks = 1u);
    if (answer != WORK_PASSED)
    {
        EMBED_CALL(gui_floated.drag, GuiFloatedCfg, .dragged = GUI_FLOATED_HELD_RIGHT);
        EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .at = answer);
    }
}

// A press of the left button on the view holds it until the release, and each move goes to it. A press on the preview
// goes to the preview
static void window_floated_part_press(const InputHandlerCfg *args)
{
    if ((args->input->button == BUTTON_RIGHT) && (cli_view_panes()->part == CLI_VIEW_FLOATED_WORK) &&
        (gui_floated.state()->dragged == 0u))
    {
        EMBED_CALL(window_floated_part_right_press, GuiWindowCtx, .input = args->input);
        return;
    }
    if (args->input->button != BUTTON_LEFT)
    {
        return;
    }
    if (cli_view_panes()->part == CLI_VIEW_FLOATED_PREVIEW)
    {
        EMBED_CALL(window_floated_preview_press, GuiWindowCtx, .x = args->input->x, .y = args->input->y);
        return;
    }
    EMBED_CALL(gui_press.count, GuiPressCfg, .x = args->input->x, .y = args->input->y);
    const unsigned int index =
        EMBED_CALL(window_work.hit, WorkCfg, .work_read = gui_work.view(), .frame = &gui_floated.state()->frame,
                   .x = args->input->x, .y = args->input->y);
    if (index == WORK_OUTSIDE)
    {
        return;
    }
    const int answer =
        EMBED_CALL(window_work.press, WorkCfg, .work = gui_work.view(), .frame = &gui_floated.state()->frame,
                   .index = index, .x = args->input->x, .y = args->input->y, .mods = args->input->mods,
                   .clicks = gui_press.state()->clicks, .command_run = window_pane_command);
    EMBED_CALL(gui_floated.drag, GuiFloatedCfg, .dragged = 1u);
    // an answer is one of the five of work.h, and not negative
    EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .at = (unsigned int)answer);
}

// The release of the button that holds the view ends the hold. The release of another button does nothing
static void window_floated_part_release(const InputHandlerCfg *args)
{
    const unsigned int held = (args->input->button == BUTTON_RIGHT) ? GUI_FLOATED_HELD_RIGHT : 1u;
    if (gui_floated.state()->dragged != held)
    {
        return;
    }
    if (cli_view_panes()->part == CLI_VIEW_FLOATED_WORK)
    {
        EMBED_CALL(window_work.released, WorkCfg, .work = gui_work.view(), .frame = &gui_floated.state()->frame,
                   .x = args->input->x, .y = args->input->y);
    }
    EMBED_CALL(gui_floated.drag, GuiFloatedCfg, .dragged = 0u);
}

// the wheel turns the rows of the view, or the items of the preview with the view beside them led along
static void window_floated_part_wheel(const InputHandlerCfg *args)
{
    if (cli_view_panes()->part == CLI_VIEW_FLOATED_WORK)
    {
        if (EMBED_CALL(window_work.wheel, WorkCfg, .work = gui_work.view(), .frame = &gui_floated.state()->frame,
                       .x = args->input->x, .y = args->input->y, .rows = args->input->rows))
        {
            gui_floated.owe();
        }
        return;
    }
    if (EMBED_CALL(gui_preview.wheel, GuiPreviewCfg, .frame = &gui_floated.state()->frame, .rows = args->input->rows))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window_read = window_own_read(), .edited = 0);
        gui_floated.owe();
    }
}

// the view takes its keys, and each key that it passes goes on to the main window
static void window_floated_part_key(const InputHandlerCfg *args)
{
    const int answer = (cli_view_panes()->part == CLI_VIEW_FLOATED_WORK)
                           ? EMBED_CALL(window_work.key, WorkCfg, .work = gui_work.view(),
                                        .frame = &gui_floated.state()->frame, .name = args->input->name)
                           : 0;
    if (answer != 0)
    {
        // an answer is one of the five of work.h, and not negative
        EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .at = (unsigned int)answer);
        return;
    }
    EMBED_CALL(window_own_key, InputHandlerCfg, .input = args->input);
}

// the view takes its typed text, and text that it passes goes on to the main window
static void window_floated_part_text(const InputHandlerCfg *args)
{
    const int answer =
        (cli_view_panes()->part == CLI_VIEW_FLOATED_WORK)
            ? EMBED_CALL(window_work.text, WorkCfg, .work = gui_work.view(), .frame = &gui_floated.state()->frame,
                         .text = args->input->text, .length = args->input->size)
            : 0;
    if (answer != 0)
    {
        // an answer is one of the five of work.h, and not negative
        EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .at = (unsigned int)answer);
        return;
    }
    EMBED_CALL(window_own_text, InputHandlerCfg, .input = args->input);
}

// the pointer gone off the window: the close mark dims
static void window_floated_part_leave(const InputHandlerCfg *args)
{
    gui_floated.owe();
}

static void window_floated_part_focus(const InputHandlerCfg *args)
{
    gui_floated.owe();
}

static const InputHandlers s_part_handlers = {{[INPUT_MOVED] = window_floated_part_move,
                                               [INPUT_DOWN] = window_floated_part_press,
                                               [INPUT_UP] = window_floated_part_release,
                                               [INPUT_WHEEL] = window_floated_part_wheel,
                                               [INPUT_KEY] = window_floated_part_key,
                                               [INPUT_TEXT] = window_floated_part_text,
                                               [INPUT_LEFT] = window_floated_part_leave,
                                               [INPUT_FOCUS] = window_floated_part_focus,
                                               [INPUT_BLUR] = window_floated_part_focus}};

void window_floated_input(const GuiWindowCtx *args)
{
    const Input *const input = args->input;
    const int closes = (input->type == INPUT_DOWN) && (input->button == BUTTON_LEFT) &&
                       EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = window_floated_close_rect(),
                                  .x = input->x, .y = input->y);
    const int part = (cli_view_panes()->part != CLI_VIEW_FLOATED_TOOL) && !closes;
    EMBED_CALL(input_event.handle, InputEventCfg, .handlers = part ? &s_part_handlers : &s_floated_handlers,
               .input = input);
}
