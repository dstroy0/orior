// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// window_floated.c: the floated tool's system window on the view's thread. View, Open Tool Window in a Window, moves
// one tool's pane out of the main window into a window of its own. The pane keeps its state, and draws through its
// table into this window's raster. Each input goes to the pane as the main window sends it to the side's pane.
//
// A row that opens a file opens it in the main window. The close mark or the system's close puts the tool back in the
// main window. The view opens and closes the system window as the tool floats and goes back (thread.c)
#include "../../cli/src/messages/messages.h"
#include "window_internal.h"

// The client's size that the window opens at, in the page's pixels. Then the close mark's box and its two diagonals'
// side, in the page's pixels
#define GUI_FLOATED_WIDTH 380u
#define GUI_FLOATED_HEIGHT 640u
#define GUI_FLOATED_CLOSE_BOX 28
#define GUI_FLOATED_CLOSE_SIDE 9

typedef struct
{
    const GuiWindow *window_read;
    GuiFrame *frame_out;
    int pixels;
} WindowFloatedCtx;

// `pixels` of the page at the floated window's scale
EMBED_INLINE int window_floated_pixels(const WindowFloatedCtx *args)
{
    return EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = args->pixels,
                      .scale = args->window_read->floated_scale);
}

// The frame that the pane draws and reads its input in: the client whole, as the side, the panel and the column. The
// pane is all the way in, and its colors are whole
EMBED_INLINE void window_floated_frame(const WindowFloatedCtx *args)
{
    const GuiWindow *const window = args->window_read;
    GuiFrame *const frame = args->frame_out;
    memor.set(&(MemoriaCfg){.dst = frame, .val = 0, .bytes = sizeof(*frame)});
    frame->width = window->floated_width;
    frame->height = window->floated_height;
    frame->scale = window->floated_scale;
    // a client's sides are far inside what an int represents
    const GuiRect client = {0, 0, (int)window->floated_width, (int)window->floated_height};
    frame->inside = client;
    frame->side = client;
    frame->terminal = client;
    frame->definitions = client;
    frame->side_share = GUI_FIXED_ONE;
    frame->terminal_share = GUI_FIXED_ONE;
}

// the close mark's box, at the right end of the pane's title row
EMBED_INLINE GuiRect window_floated_close_rect(const WindowFloatedCtx *args)
{
    const int box = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = args->window_read,
                               .pixels = GUI_FLOATED_CLOSE_BOX);
    const int head = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = args->window_read,
                                .pixels = GUI_PANE_SIDE_HEAD);
    // a client's side is far inside what an int represents
    return (GuiRect){(int)args->window_read->floated_width - box, (head - box) / 2, box, box};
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
    const GuiWindow *const window = args->window_read;
    if (g_gui_tools[args->at].side)
    {
        // the tools are fewer than an int counts
        return (window->side_menu.displayed == (int)args->at) && !window->side_menu.collapsed;
    }
    return EMBED_CALL(window_tool_shown, GuiWindowCtx, .window_read = window, .at = args->at);
}

// The tool `at` floated in its own window, or none where `at` is g_gui_tools_count. A tool in the main window leaves
// it as it floats. The tool that floated before goes back to the main window
void window_floated_set(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const int before = window->floated_tool;
    if ((args->at < g_gui_tools_count) &&
        EMBED_CALL(window_floated_in, GuiWindowCtx, .window_read = window, .at = args->at))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = args->at);
    }
    // the tools' count is far inside what an int represents
    const int at = (args->at < g_gui_tools_count) ? (int)args->at : GUI_SIDE_MENU_NONE;
    window->floated_tool = at;
    // the tool that floated before is among the tools
    if ((before != GUI_SIDE_MENU_NONE) && (before != at) &&
        !EMBED_CALL(window_floated_in, GuiWindowCtx, .window_read = window, .at = (unsigned int)before))
    {
        EMBED_CALL(window_tool_toggle, GuiWindowCtx, .window = window, .at = (unsigned int)before);
    }
    window->floated_pending = 1;
    window->pending = 1;
    if (at != GUI_SIDE_MENU_NONE)
    {
        EMBED_CALL(window_pane_read_event, GuiWindowCtx, .window = window, .event = GUI_PANE_DISPLAYED);
    }
}

void gui_window_floated_want(const GuiWindowDialogWantCfg *args)
{
    const int scale = args->window->frame.scale;
    *args->width_pointer = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                    .pixels = (int)GUI_FLOATED_WIDTH, .scale = scale);
    *args->height_pointer = (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg,
                                                     .pixels = (int)GUI_FLOATED_HEIGHT, .scale = scale);
}

void gui_window_floated_resize(const GuiWindowWidthCfg *args)
{
    GuiWindow *const window = args->window;
    const unsigned int width = args->width;
    const unsigned int height = args->height;
    // the zoom of the main window over the scale that the system draws this window at
    const int system = (window->system_scale > 0) ? window->system_scale : GUI_SCALE_ONE;
    window->floated_scale = (args->system_scale * window->frame.scale) / system;
    window->floated_width = width;
    window->floated_height = height;
    window->floated_pending = 1;
    // The raster's pixels are for as long as the view does, as the system shows them again each time it paints. The
    // window makes them once, with room for the largest monitor
    if (window->floated_raster.pixels == NULL)
    {
        const unsigned int max_width = (width > window->display_width) ? width : window->display_width;
        const unsigned int max_height = (height > window->display_height) ? height : window->display_height;
        if (!EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &window->floated_raster, .width = max_width,
                        .height = max_height, .part = GUI_BLOCK_FLOATED))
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
    const GuiWindow *const window = args->window;
    CliViewHits *const hits = args->hits;
    hits->width = window->floated_width;
    hits->height = window->floated_height;
    hits->border = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = GUI_BORDER);
    hits->minimize = (GuiRect){0, 0, 0, 0};
    hits->maximize = (GuiRect){0, 0, 0, 0};
    hits->close = (GuiRect){0, 0, 0, 0};
    // the close mark takes its presses, and the rest of the pane's title row moves the window
    hits->client[0] = EMBED_CALL(window_floated_close_rect, WindowFloatedCtx, .window_read = window);
    hits->clients = 1u;
    // a client's side is far inside what an int represents
    hits->caption = (GuiRect){
        0, 0, (int)window->floated_width,
        EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = GUI_PANE_SIDE_HEAD)};
}

unsigned int gui_window_floated_hit(const GuiWindowInputCfg *args)
{
    GuiRect client[GUI_WINDOW_HIT_CLIENTS];
    CliViewHits hits = {.client = client};
    EMBED_CALL(gui_window_floated.hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return cli_view_hit_of(&(CliViewThreadCfg){.hits = &hits, .x = args->input->x, .y = args->input->y});
}

void gui_window_floated_draw(const GuiWindowCfg *args)
{
    GuiWindow *const window = args->window;
    window->floated_pending = 0;
    const GuiPaneTable *const table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window);
    if ((window->floated_raster.pixels == NULL) || (table == NULL))
    {
        return;
    }
    GuiFrame frame;
    EMBED_CALL(window_floated_frame, WindowFloatedCtx, .window_read = window, .frame_out = &frame);
    const GuiPalette *const palette = window->palette;
    EMBED_CALL(gui_raster_rect_color.fill, GuiRasterRectColorCfg, .raster = &window->floated_raster,
               .rect = frame.inside, .color = palette->surface);
    EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table,
               .pane_read = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .frame = &frame,
               .raster = &window->floated_raster, .glyphs = &window->glyphs, .icons = &window->icons,
               .palette = palette, .title = cli_message(g_gui_tools[window->floated_tool].label),
               .tree = (window->title != NULL) ? window->title : "",
               .cursor_line = (window->editor.frame != NULL) ? window->editor.frame->cursor.line : 0ULL);
    // the close mark: two diagonals in the middle of its box, brighter under the pointer
    const GuiRect close = EMBED_CALL(window_floated_close_rect, WindowFloatedCtx, .window_read = window);
    const int side =
        EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .window_read = window, .pixels = GUI_FLOATED_CLOSE_SIDE);
    const int left = close.x + ((close.width - side) / 2);
    const int top = close.y + ((close.height - side) / 2);
    const GuiColor color = EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = close,
                                      .x = window->floated_pointer.x, .y = window->floated_pointer.y) &&
                                   window->floated_pointer.shown
                               ? palette->hover
                               : palette->text_2;
    EMBED_CALL(gui_raster_color_x_0.line, GuiRasterColorX0Cfg, .raster = &window->floated_raster, .x0 = left, .y0 = top,
               .x1 = left + side, .y1 = top + side, .color = color);
    EMBED_CALL(gui_raster_color_x_0.line, GuiRasterColorX0Cfg, .raster = &window->floated_raster, .x0 = left + side,
               .y0 = top, .x1 = left, .y1 = top + side, .color = color);
}

void gui_window_floated_close(const GuiWindowCfg *args)
{
    EMBED_CALL(window_floated_set, GuiWindowCtx, .window = args->window, .at = g_gui_tools_count);
}

static void window_floated_move(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    const GuiPaneTable *const table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window);
    GuiFrame frame;
    EMBED_CALL(window_floated_frame, WindowFloatedCtx, .window_read = window, .frame_out = &frame);
    (void)EMBED_CALL(gui_pane.move, GuiPaneCfg, .table = table,
                     .pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .frame = &frame,
                     .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    // the close mark brightens and dims as the pointer comes and goes
    window->floated_pending = 1;
}

// A press of the left button: on the close mark the tool goes back to the main window. On the pane's head it runs the
// head's action, and on a row it presses the row. A row that opens a file opens it in the main window
static void window_floated_press(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    const GuiPaneTable *const table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window);
    if ((args->input->button != GUI_BUTTON_LEFT) || (table == NULL))
    {
        return;
    }
    if (EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg,
                   .rect = EMBED_CALL(window_floated_close_rect, WindowFloatedCtx, .window_read = window),
                   .x = args->input->x, .y = args->input->y))
    {
        EMBED_CALL(window_floated_set, GuiWindowCtx, .window = window, .at = g_gui_tools_count);
        return;
    }
    GuiFrame frame;
    EMBED_CALL(window_floated_frame, WindowFloatedCtx, .window_read = window, .frame_out = &frame);
    GuiPane *const pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window);
    // a press anywhere first takes the keys from the pane's field, and a press on the field gives them back
    pane->keys = 0;
    const unsigned int action =
        EMBED_CALL(gui_pane.head_hit, GuiPaneCfg, .table = table, .pane_read = pane, .frame = &frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    window->floated_pending = 1;
    window->pending = 1;
    if (action != 0u)
    {
        EMBED_CALL(gui_pane.action, GuiPaneCfg, .table = table, .pane = pane, .which = action,
                   .root = cli_command_line_root(), .save_all = window_save_all, .file_reread = window_file_reread,
                   .command_run = window_pane_command, .context = window);
        return;
    }
    unsigned int row = 0u;
    if (!EMBED_CALL(gui_pane.hit, GuiPaneCfg, .table = table, .pane_read = pane, .frame = &frame, .x = args->input->x,
                    .y = args->input->y, .row_pointer = &row))
    {
        return;
    }
    GuiPaneOpen open = {NULL, {0ULL, 0ULL}, 0};
    if (EMBED_CALL(gui_pane.press, GuiPaneCfg, .table = table, .row = row, .frame = &frame, .pane = pane,
                   .pane_read = pane, .x = args->input->x, .y = args->input->y, .glyphs = &window->glyphs,
                   .root = cli_command_line_root(), .open_out = &open))
    {
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open.path,
                   .place = open.placed ? &open.place : NULL);
    }
}

static void window_floated_wheel(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    GuiFrame frame;
    EMBED_CALL(window_floated_frame, WindowFloatedCtx, .window_read = window, .frame_out = &frame);
    if (EMBED_CALL(gui_pane.wheel, GuiPaneCfg,
                   .table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .frame = &frame,
                   .rows = args->input->rows))
    {
        window->floated_pending = 1;
    }
}

// the pane's field takes the key while it has the keys
static void window_floated_key(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    if (EMBED_CALL(gui_pane.key, GuiPaneCfg,
                   .table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .name = args->input->name,
                   .root = cli_command_line_root(), .save_all = window_save_all, .context = window))
    {
        window->floated_pending = 1;
    }
}

// the pane's field takes the text while it has the keys
static void window_floated_text(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    if (EMBED_CALL(gui_pane.text, GuiPaneCfg,
                   .table = EMBED_CALL(window_floated_table, GuiWindowCtx, .window_read = window),
                   .pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = window), .text = args->input->text,
                   .length = args->input->size, .root = cli_command_line_root()))
    {
        window->floated_pending = 1;
    }
}

// the pointer gone off the window: no row is under it, and the close mark dims
static void window_floated_leave(const GuiInputHandlerCfg *args)
{
    GuiPane *const pane = EMBED_CALL(window_floated_pane, GuiWindowCtx, .window = args->window);
    pane->pointed = GUI_PANE_NONE;
    args->window->floated_pending = 1;
}

static void window_floated_focus(const GuiInputHandlerCfg *args)
{
    args->window->floated_focused = 1;
    args->window->floated_pending = 1;
}

static void window_floated_blur(const GuiInputHandlerCfg *args)
{
    args->window->floated_focused = 0;
    args->window->floated_pending = 1;
}

static const GuiInputHandlers s_floated_handlers = {{[GUI_INPUT_MOVED] = window_floated_move,
                                                     [GUI_INPUT_DOWN] = window_floated_press,
                                                     [GUI_INPUT_WHEEL] = window_floated_wheel,
                                                     [GUI_INPUT_KEY] = window_floated_key,
                                                     [GUI_INPUT_TEXT] = window_floated_text,
                                                     [GUI_INPUT_LEFT] = window_floated_leave,
                                                     [GUI_INPUT_FOCUS] = window_floated_focus,
                                                     [GUI_INPUT_BLUR] = window_floated_blur}};

void gui_window_floated_input(const GuiWindowInputTypeCfg *args)
{
    if (args->window->floated_tool == GUI_SIDE_MENU_NONE)
    {
        return;
    }
    EMBED_CALL(gui_input_event.handle, GuiInputEventCfg, .handlers = &s_floated_handlers, .window = args->window,
               .input = args->input);
    // the pointer is on a surface of its own: its move draws nothing on the main window's frame
    (void)EMBED_CALL(gui_window_pointer_table.surface, GuiWindowPointerCfg, .pointer = &args->window->floated_pointer,
                     .input = args->input,
                     .hit = EMBED_CALL(gui_window_floated.hit, GuiWindowInputCfg, .window_read = args->window,
                                       .input = args->input));
}
