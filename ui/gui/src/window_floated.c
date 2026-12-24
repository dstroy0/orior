// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_floated.c: the floated tool's system window on the view's thread. View, Open Tool Window in a Window, moves
// one tool's pane out of the main window into a window of its own. The pane keeps its state, and draws through its
// table into this window's raster. Each input goes to the pane as the main window sends it to the side's pane.
//
// A row that opens a file opens it in the main window. The close mark or the system's close puts the tool back in the
// main window. The view opens and closes the system window as the tool floats and goes back (thread.c)
#include "../../../includes/messages/messages.h"
#include "window_internal.h"

// The client's size that the window opens at, in the page's pixels. Then the close mark's box and its two diagonals'
// side, in the page's pixels
#define GUI_FLOATED_WIDTH 380u
#define GUI_FLOATED_HEIGHT 640u
#define GUI_FLOATED_CLOSE_BOX 28
#define GUI_FLOATED_CLOSE_SIDE 9

typedef struct
{
    const WindowWindow *window_read;
    WindowFrame *frame_out;
    int pixels;
} WindowFloatedCtx;

// `pixels` of the page at the floated window's scale
EMBED_INLINE int window_floated_pixels(const WindowFloatedCtx *args)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = args->pixels,
                      .scale = args->window_read->floated_scale);
}

// whether the floated tool is the terminal
int window_floated_terminal(const GuiWindowCtx *args)
{
    const int at = args->window_read->floated_tool;
    // the floated tool is among the tools
    return (at >= 0) &&
           cellul.eq(&(CatenaFinitaCfg){.src = g_tools[at].name, .other = "terminal", .cap = NAME_MAX_LEN});
}

// The frame that the pane draws and reads its input in: the client whole, as the side, the panel and the column. The
// pane is all the way in, and its colors are whole. The terminal is under the title row, its tabs' head over its
// screens
EMBED_INLINE void window_floated_frame(const WindowFloatedCtx *args)
{
    const WindowWindow *const window = args->window_read;
    WindowFrame *const frame = args->frame_out;
    memor.set(&(MemoriaCfg){.dst = frame, .val = 0, .bytes = sizeof(*frame)});
    frame->width = window->floated_width;
    frame->height = window->floated_height;
    frame->scale = window->floated_scale;
    // a client's sides are far inside what an int represents
    const Rect client = {0, 0, (int)window->floated_width, (int)window->floated_height};
    frame->inside = client;
    frame->side = client;
    frame->terminal = client;
    frame->definitions = client;
    frame->right = client;
    frame->side_share = FIXED_ONE;
    frame->terminal_share = FIXED_ONE;
    if (EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window))
    {
        const int title =
            EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = GUI_PANE_SIDE_HEAD);
        const int head = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window,
                                    .pixels = (2 * TERMINAL_LINE) + TERMINAL_STRIP);
        const int below = (client.height > title) ? (client.height - title) : 0;
        frame->terminal = (Rect){0, title, client.width, below};
        frame->terminal_views =
            (Rect){0, title + ((below > head) ? head : below), client.width, (below > head) ? (below - head) : 0};
        frame->terminal_height = below;
    }
}

// The floated window's frame made again, as its size, its scale or its tool changes. The terminal's screens pass their
// columns and rows on where the frame moved them
void window_floated_layout(const GuiWindowCtx *args)
{
    EMBED_CALL(window_floated_frame, WindowFloatedCtx, .window_read = args->window,
               .frame_out = &args->window->floated_frame);
    EMBED_CALL(window_floated_part_frame, GuiWindowCtx, .window = args->window);
    if (EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = args->window))
    {
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = args->window);
    }
}

// the close mark's box, at the right end of the pane's title row
EMBED_INLINE Rect window_floated_close_rect(const WindowFloatedCtx *args)
{
    const int box = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = args->window_read,
                               .pixels = GUI_FLOATED_CLOSE_BOX);
    const int head = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = args->window_read,
                                .pixels = GUI_PANE_SIDE_HEAD);
    // a client's side is far inside what an int represents
    return (Rect){(int)args->window_read->floated_width - box, (head - box) / 2, box, box};
}

// the table and the pane of the floated tool, NULL for the table where no tool floats
EMBED_INLINE GuiPane *window_floated_pane(const GuiWindowCtx *args)
{
    // the floated tool is among the tools
    return &args->window->panes[(args->window->floated_tool >= 0) ? (unsigned int)args->window->floated_tool : 0u];
}

// Whether the main window's last change left the tool `at` in it: the side's tool not collapsed, or the panel's tool. A
// pane that slides away is out, though it is still in sight
EMBED_INLINE int window_floated_in(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    if (EMBED_CALL(window_side_menu.dock, SideMenuCfg, .side_menu_read = &window->chrome.side_menu, .at = args->at) ==
        TOOL_DOCK_LEFT)
    {
        // the tools are fewer than an int counts
        return (window->chrome.side_menu.displayed == (int)args->at) && !window->chrome.side_menu.collapsed;
    }
    return EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = args->at);
}

// The tool `at` floated in its own window, or none where `at` is g_tools_count. A tool in the main window leaves
// it as it floats. The tool that floated before goes back to the main window.
//
// The terminal's panel stays open while the terminal floats, and the main window lays itself out with no panel. A
// closed panel opens as the terminal floats
void window_floated_set(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const int before = window->floated_tool;
    const int terminal_before = EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window);
    const int terminal =
        (args->at < g_tools_count) &&
        cellul.eq(&(CatenaFinitaCfg){.src = g_tools[args->at].name, .other = "terminal", .cap = NAME_MAX_LEN});
    if (terminal && !window->terminal.panel.open)
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = args->at);
    }
    else if (!terminal && (args->at < g_tools_count) &&
             EMBED_CALL(window_floated_in, GuiWindowCtx, .window_read = window, .at = args->at))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = args->at);
    }
    // the tools' count is far inside what an int represents
    const int at = (args->at < g_tools_count) ? (int)args->at : SIDE_MENU_NONE;
    window->floated_tool = at;
    window->floated_part = GUI_FLOATED_TOOL;
    window->floated_dragged = 0u;
    // the tool that floated before is among the tools
    if ((before != SIDE_MENU_NONE) && (before != at) && !terminal_before &&
        !EMBED_CALL(window_floated_in, GuiWindowCtx, .window_read = window, .at = (unsigned int)before))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = (unsigned int)before);
    }
    EMBED_CALL(window_floated_frame, WindowFloatedCtx, .window_read = window, .frame_out = &window->floated_frame);
    if (terminal || terminal_before)
    {
        EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
    }
    window->floated_pending = 1;
    window->pending = 1;
    if (at != SIDE_MENU_NONE)
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
    }
}

void gui_window_floated_want(const GuiWindowDialogWantCfg *args)
{
    const int scale = args->window->frame.scale;
    *args->width_pointer = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                    .pixels = (int)GUI_FLOATED_WIDTH, .scale = scale);
    *args->height_pointer = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                     .pixels = (int)GUI_FLOATED_HEIGHT, .scale = scale);
}

static void window_floated_resize_called(const GuiWindowWidthCfg *args)
{
    WindowWindow *const window = args->window;
    const unsigned int width = args->width;
    const unsigned int height = args->height;
    // the zoom of the main window over the scale that the system draws this window at
    const int system = (window->system_scale > 0) ? window->system_scale : SCALE_ONE;
    window->floated_scale = (args->system_scale * window->frame.scale) / system;
    window->floated_width = width;
    window->floated_height = height;
    window->floated_pending = 1;
    EMBED_CALL(window_floated_layout, GuiWindowCtx, .window = window);
    // The raster's pixels are for as long as the view does, as the system shows them again each time it paints. The
    // window makes them once, with room for the largest monitor
    if (window->floated_raster.pixels == NULL)
    {
        const unsigned int max_width = (width > window->display_width) ? width : window->display_width;
        const unsigned int max_height = (height > window->display_height) ? height : window->display_height;
        if (!EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &window->floated_raster, .width = max_width,
                        .height = max_height, .part = BLOCK_FLOATED))
        {
            return;
        }
        window->floated_capacity = (unsigned long long)max_width * max_height;
    }
    if (((unsigned long long)width * height) > window->floated_capacity)
    {
        return;
    }
    window->floated_raster.width = width;
    window->floated_raster.height = height;
}

void gui_window_floated_hits(const GuiWindowHitsCfg *args)
{
    const WindowWindow *const window = args->window;
    ViewHits *const hits = args->hits;
    hits->width = window->floated_width;
    hits->height = window->floated_height;
    hits->border = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = BORDER);
    hits->minimize = (Rect){0, 0, 0, 0};
    hits->maximize = (Rect){0, 0, 0, 0};
    hits->close = (Rect){0, 0, 0, 0};
    // the close mark takes its presses, and the rest of the pane's title row moves the window
    hits->client[0] = EMBED_CALL(window_floated_close_rect, WindowFloatedCtx, .window_read = window);
    hits->clients = 1u;
    // a client's side is far inside what an int represents
    hits->caption = (Rect){
        0, 0, (int)window->floated_width,
        EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = GUI_PANE_SIDE_HEAD)};
}

unsigned int gui_window_floated_hit(const GuiWindowInputCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_floated.hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return EMBED_CALL(gui_chrome.hit_of, GuiChromeCfg, .hits_read = &hits, .x = args->input->x, .y = args->input->y);
}

// the terminal's title row, its name in the face of a pane's head, and its tabs and screens under it
EMBED_INLINE void window_floated_terminal_draw(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    const WindowFrame *const frame = &window->floated_frame;
    // the caller drew no floated tool below 0, and the read keeps the place inside the tools as window_floated_pane
    // does
    const unsigned int tool = (window->floated_tool >= 0) ? (unsigned int)window->floated_tool : 0u;
    const char *const title = command_line_message(g_tools[tool].label);
    const int head =
        EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = GUI_PANE_SIDE_HEAD);
    const unsigned int size = (unsigned int)EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window,
                                                       .pixels = (int)GUI_PANE_SIDE_HEAD_SIZE);
    (void)EMBED_CALL(
        glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = &window->floated_raster, .glyphs = &window->glyphs,
        .face = FACE_HEAD, .size = size,
        .x_f32 = (float)EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = 15),
        .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = &window->glyphs, .face = FACE_HEAD,
                        .size = size, .top = 0, .pixel_height = head),
        .text = title, .length = cellul.len(&(CatenaFinitaCfg){.src = title, .cap = 64ULL}),
        .color = window->palette->text_2, .clip = frame->inside);
    EMBED_CALL(gui_terminal.draw, GuiTerminalCfg, .terminal_read = &window->terminal, .frame = frame,
               .glyphs = &window->glyphs, .raster = &window->floated_raster, .palette = window->palette);
}

static void window_floated_draw_called(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    window->floated_pending = 0;
    const GuiPaneTable *const table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window);
    const int terminal = EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window);
    const int part = window->floated_part != GUI_FLOATED_TOOL;
    // a floated tool is among the tools, and the draw below names it by its place
    if ((window->floated_raster.pixels == NULL) ||
        (!part && ((window->floated_tool < 0) || ((table == NULL) && !terminal))))
    {
        return;
    }
    const WindowFrame *const frame = &window->floated_frame;
    const Palette *const palette = window->palette;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &window->floated_raster, .rect = frame->inside,
               .color = palette->surface);
    if (part)
    {
        EMBED_CALL(window_floated_part_draw, GuiWindowCtx, .window = window);
    }
    else if (terminal)
    {
        EMBED_CALL(window_floated_terminal_draw, GuiWindowCtx, .window = window);
    }
    else
    {
        // the tool's place, read past the test above
        const unsigned int tool = (unsigned int)window->floated_tool;
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table,
                   .pane_read = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .frame = frame,
                   .raster = &window->floated_raster, .glyphs = &window->glyphs, .icons = &window->icons,
                   .palette = palette, .title = command_line_message(g_tools[tool].label),
                   .tree = (window->title != NULL) ? window->title : "",
                   .cursor_line = (window->editor.frame != NULL) ? window->editor.frame->cursor.line : 0ULL);
    }
    // the close mark: two diagonals in the middle of its box, brighter under the pointer
    const Rect close = EMBED_CALL(window_floated_close_rect, WindowFloatedCtx, .window_read = window);
    const int side =
        EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = GUI_FLOATED_CLOSE_SIDE);
    const int left = close.x + ((close.width - side) / 2);
    const int top = close.y + ((close.height - side) / 2);
    const Color color = EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = close,
                                   .x = window->floated_pointer.x, .y = window->floated_pointer.y) &&
                                window->floated_pointer.shown
                            ? palette->hover
                            : palette->text_2;
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = &window->floated_raster, .x0 = left, .y0 = top,
               .x1 = left + side, .y1 = top + side, .color = color);
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = &window->floated_raster, .x0 = left + side, .y0 = top,
               .x1 = left, .y1 = top + side, .color = color);
}

static void window_floated_close_called(const GuiWindowCfg *args)
{
    EMBED_CALL(window_floated_set, GuiWindowCtx, .window = args->window, .at = g_tools_count);
}

// The terminal's place under the pointer, with a drag's choice in the screen that the drag began in. `on` is 1 for the
// release that ends the drag. The terminal reads again where its choice moved
EMBED_INLINE void window_floated_terminal_pointed(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    unsigned long long row = 0ULL;
    unsigned long long column = 0ULL;
    const unsigned int view = window->floated_dragged - 1u;
    (void)EMBED_CALL(gui_terminal.cell_at, GuiTerminalCfg, .terminal_read = &window->terminal,
                     .frame = &window->floated_frame, .glyphs = &window->glyphs, .view = view, .x = args->x,
                     .y = args->y, .row = &row, .column = &column);
    const TerminalTabsPressCfg pointed = {TERMINAL_HIT_PANE, view, row, column, 1u, 0, args->on};
    if (terminal_tabs_pointer(&pointed))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
    }
}

static void window_floated_move(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    if (window->floated_dragged != 0u)
    {
        EMBED_CALL(window_floated_terminal_pointed, GuiWindowCtx, .window = window, .x = args->input->x,
                   .y = args->input->y, .on = 0);
    }
    (void)EMBED_CALL(
        gui_pane.move, GuiPaneCfg, .table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window),
        .pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .frame = &window->floated_frame,
        .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    // the close mark brightens and dims as the pointer comes and goes
    window->floated_pending = 1;
}

// the release of the left button that ends a drag in a terminal's screen
static void window_floated_release(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    if ((window->floated_dragged != 0u) && (args->input->button != BUTTON_RIGHT))
    {
        EMBED_CALL(window_floated_terminal_pointed, GuiWindowCtx, .window = window, .x = args->input->x,
                   .y = args->input->y, .on = 1);
        window->floated_dragged = 0u;
    }
}

// A press on the terminal is the terminal's: a tab, its close, a new tab, a split, or a screen, which takes the keys. A
// press on a screen begins a drag of its choice
EMBED_INLINE void window_floated_terminal_press(const GuiWindowCtx *args)
{
    WindowWindow *const window = args->window;
    GuiWindowHit hit = {CLI_HIT_NONE, 0u, 0u, 0ULL, 0ULL};
    hit.hit = EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .terminal_read = &window->terminal,
                         .frame = &window->floated_frame, .glyphs = &window->glyphs, .x = args->x, .y = args->y,
                         .index = &hit.index, .row = &hit.row, .column = &hit.column);
    const unsigned int terminal_hit = EMBED_CALL(window_terminal_hit, GuiWindowCtx, .hit = &hit);
    if (terminal_hit == 0u)
    {
        return;
    }
    const TerminalTabsPressCfg pressed = {terminal_hit, hit.index, hit.row, hit.column, 1u, 0, 0};
    terminal_tabs_press(&pressed);
    (void)terminal_tabs_keys_follow(&(TerminalTabsPressCfg){.hit = terminal_hit, .index = hit.index});
    window->floated_dragged = (hit.hit == CLI_HIT_TERMINAL) ? (hit.index + 1u) : 0u;
    EMBED_CALL(window_terminal, GuiWindowCtx, .window = window);
}

// A press of the left button: on the close mark the tool goes back to the main window. On the pane's head it runs the
// head's action, and on a row it presses the row. A row that opens a file opens it in the main window
static void window_floated_press(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    const GuiPaneTable *const table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window);
    const int terminal = EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window);
    if ((args->input->button != BUTTON_LEFT) ||
        ((table == NULL) && !terminal && (window->floated_part == GUI_FLOATED_TOOL)))
    {
        return;
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                   .rect = EMBED_CALL(window_floated_close_rect, WindowFloatedCtx, .window_read = window),
                   .x = args->input->x, .y = args->input->y))
    {
        EMBED_CALL(window_floated_set, GuiWindowCtx, .window = window, .at = g_tools_count);
        return;
    }
    window->floated_pending = 1;
    if (terminal)
    {
        EMBED_CALL(window_floated_terminal_press, GuiWindowCtx, .window = window, .x = args->input->x,
                   .y = args->input->y);
        return;
    }
    const WindowFrame *const frame = &window->floated_frame;
    GuiPane *const pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window);
    // a press anywhere first takes the keys from the pane's field, and a press on the field gives them back
    pane->keys = 0;
    const unsigned int action =
        EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = pane, .frame = frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    window->pending = 1;
    if (action != 0u)
    {
        EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane = pane, .which = action,
                   .root = command_line_root(), .save_all = window_save_all, .file_reread = window_file_reread,
                   .command_run = window_pane_command, .context = window);
        return;
    }
    unsigned int row = 0u;
    if (!EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_read = pane, .frame = frame, .x = args->input->x,
                    .y = args->input->y, .row_pointer = &row))
    {
        return;
    }
    GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0, 0};
    if (EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = row, .frame = frame, .pane = pane,
                   .pane_read = pane, .x = args->input->x, .y = args->input->y, .glyphs = &window->glyphs,
                   .root = command_line_root(), .open_out = &open))
    {
        EMBED_CALL(window_pane_opened, GuiWindowCtx, .window = window, .open = &open);
    }
}

// the wheel over a terminal's screen scrolls it, and over the pane it scrolls the pane's rows
static void window_floated_wheel(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    unsigned int view = 0u;
    if (EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window) &&
        (EMBED_CALL(gui_terminal.hit, GuiTerminalCfg, .terminal_read = &window->terminal,
                    .frame = &window->floated_frame, .glyphs = &window->glyphs, .x = args->input->x,
                    .y = args->input->y, .index = &view) == CLI_HIT_TERMINAL))
    {
        terminal_tabs_wheel(&(TerminalTabsCfg){.view = view, .notches = args->input->rows});
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    if (EMBED_CALL(gui_pane.wheel, GuiPaneCfg,
                   .table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window),
                   .frame = &window->floated_frame, .rows = args->input->rows))
    {
        window->floated_pending = 1;
    }
}

// the terminal takes the key while it has the keys, and else the pane's field while it has them
static void window_floated_key(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    const char *terminal_command = NULL;
    const int terminal = EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window);
    if (terminal && terminal_tabs_key(&(TerminalTabsCfg){.name = args->input->name, .command_out = &terminal_command}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    // a key of a command of the panel's menu runs that command as the window runs any command
    if (terminal_command != NULL)
    {
        (void)EMBED_CALL(window_command_run, GuiWindowCtx, .window = window, .name = terminal_command);
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    if (EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .name = args->input->name,
                   .root = command_line_root(), .save_all = window_save_all, .command_run = window_pane_command,
                   .context = window))
    {
        window->floated_pending = 1;
    }
}

// the terminal takes the text while it has the keys, and else the pane's field while it has them
static void window_floated_text(const InputHandlerCfg *args)
{
    WindowWindow *const window = args->window;
    if (EMBED_CALL(window_floated_terminal, GuiWindowCtx, .window_read = window) &&
        terminal_tabs_text(&(TerminalTabsCfg){.bytes = args->input->text, .length = args->input->size}))
    {
        EMBED_CALL(window_terminal_take, GuiWindowCtx, .window = window);
        return;
    }
    if (EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .text = args->input->text,
                   .length = args->input->size, .root = command_line_root()))
    {
        window->floated_pending = 1;
    }
}

// the pointer gone off the window: no row is under it, and the close mark dims
static void window_floated_leave(const InputHandlerCfg *args)
{
    GuiPane *const pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = args->window);
    pane->pointed = GUI_PANE_NONE;
    args->window->floated_pending = 1;
}

static void window_floated_focus(const InputHandlerCfg *args)
{
    args->window->floated_focused = 1;
    args->window->floated_pending = 1;
}

static void window_floated_blur(const InputHandlerCfg *args)
{
    args->window->floated_focused = 0;
    args->window->floated_pending = 1;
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

// The input of the floated tool, or of the floated view or preview. A press on the close mark is the floated window's
// own, whatever floats in it
static void window_floated_input_called(const GuiWindowInputTypeCfg *args)
{
    WindowWindow *const window = args->window;
    const Input *const input = args->input;
    if (!EMBED_CALL(gui_window_floated.open, GuiWindowCfg, .window = window))
    {
        return;
    }
    const int closes =
        (input->type == INPUT_DOWN) && (input->button == BUTTON_LEFT) &&
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg,
                   .rect = EMBED_CALL(window_floated_close_rect, WindowFloatedCtx, .window_read = window),
                   .x = input->x, .y = input->y);
    if ((window->floated_part != GUI_FLOATED_TOOL) && !closes)
    {
        EMBED_CALL(window_floated_part_input, GuiWindowCtx, .window = window, .input = input);
    }
    else
    {
        EMBED_CALL(input_event.handle, InputEventCfg, .handlers = &s_floated_handlers, .window = window,
                   .input = input);
    }
    // the pointer is on a surface of its own: its move draws nothing on the main window's frame
    (void)EMBED_CALL(gui_window_pointer_table.surface, GuiWindowPointerCfg, .pointer = &args->window->floated_pointer,
                     .input = args->input,
                     .hit = EMBED_CALL(gui_window_floated.hit, GuiWindowInputCfg, .window_read = args->window,
                                       .input = args->input));
}

// Each call that reads the terminal's frames takes them as it begins, and gives them back as it ends
void gui_window_floated_resize(const GuiWindowWidthCfg *args)
{
    window_frames_taken();
    window_floated_resize_called(args);
    window_frames_given();
}

void gui_window_floated_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_floated_draw_called(args);
    window_frames_given();
}

void gui_window_floated_close(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_floated_close_called(args);
    window_frames_given();
}

void gui_window_floated_input(const GuiWindowInputTypeCfg *args)
{
    window_frames_taken();
    window_floated_input_called(args);
    window_frames_given();
}
