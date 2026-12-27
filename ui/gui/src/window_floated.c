// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_floated.c: the frame, the hits and the draw of the floated window (window_floated.h)
#include "window_floated.h"
#include "floated_raster.h"
#include "gui_work.h"
#include "window_settings.h"

// The client's size that the window opens at, in the page's pixels. Then the close mark's box and its two diagonals'
// side, in the page's pixels
#define GUI_FLOATED_WIDTH 380u
#define GUI_FLOATED_HEIGHT 640u
#define GUI_FLOATED_CLOSE_BOX 28
#define GUI_FLOATED_CLOSE_SIDE 9

static GuiFloated s_floated;

const GuiFloated *gui_floated_state(void)
{
    return &s_floated;
}

Pointer *gui_floated_pointer(void)
{
    return &s_floated.pointer;
}

void gui_floated_size(const GuiFloatedCfg *args)
{
    s_floated.scale = args->scale;
    s_floated.width = args->width;
    s_floated.height = args->height;
}

void gui_floated_drag(const GuiFloatedCfg *args)
{
    s_floated.dragged = args->dragged;
}

void gui_floated_owe(void)
{
    s_floated.pending = 1;
}

void gui_floated_drawn(void)
{
    s_floated.pending = 0;
}

// `pixels` of the page at the floated window's scale
int window_floated_pixels(const WindowFloatedCtx *args)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = args->pixels, .scale = s_floated.scale);
}

// whether the floated tool is the terminal
int window_floated_terminal(void)
{
    const int at = cli_view_panes()->floated;
    // the floated tool is among the tools
    return (at >= 0) &&
           cellul.eq(&(CatenaFinitaCfg){.src = cli_view_tools[at].name, .other = "terminal", .cap = NAME_MAX_LEN});
}

// The frame that the pane draws and reads its input in: the client whole, as the side, the panel and the column. The
// pane is all the way in, and its colors are whole. The terminal is under the title row, its tabs' head over its
// screens
static void window_floated_frame(void)
{
    WindowFrame *const frame = &s_floated.frame;
    memor.set(&(MemoriaCfg){.dst = frame, .val = 0, .bytes = EMBED_SIZEOF(*frame)});
    frame->width = s_floated.width;
    frame->height = s_floated.height;
    frame->scale = s_floated.scale;
    // a client's sides are far inside what an int represents
    const Rect client = {0, 0, (int)s_floated.width, (int)s_floated.height};
    frame->inside = client;
    frame->side = client;
    frame->terminal = client;
    frame->column = client;
    frame->right = client;
    frame->side_share = FIXED_ONE;
    frame->terminal_share = FIXED_ONE;
    if (window_floated_terminal())
    {
        const int title = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .pixels = GUI_PANE_SIDE_HEAD);
        const int head =
            EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .pixels = (2 * TERMINAL_LINE) + TERMINAL_STRIP);
        const int below = (client.height > title) ? (client.height - title) : 0;
        frame->terminal = (Rect){0, title, client.width, below};
        frame->terminal_views =
            (Rect){0, title + ((below > head) ? head : below), client.width, (below > head) ? (below - head) : 0};
        frame->terminal_height = below;
    }
}

// The view or the preview takes the client under the title row, as the editor's rect and the preview's rect. The
// preview shows as it shows beside the text
static void window_floated_part_frame(void)
{
    WindowFrame *const frame = &s_floated.frame;
    const int title =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_PANE_SIDE_HEAD, .scale = s_floated.scale);
    const int below = (frame->inside.height > title) ? (frame->inside.height - title) : 0;
    const Rect part = {0, title, frame->inside.width, below};
    frame->editor = part;
    frame->preview = part;
    frame->preview_mode = FRAME_PREVIEW_BESIDE;
}

// the close mark's box, at the right end of the pane's title row
Rect window_floated_close_rect(void)
{
    const int box = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .pixels = GUI_FLOATED_CLOSE_BOX);
    const int head = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .pixels = GUI_PANE_SIDE_HEAD);
    // a client's side is far inside what an int represents
    return (Rect){(int)s_floated.width - box, (head - box) / 2, box, box};
}

// the number of the pane that the floated tool draws in, and the first tool's where no tool floats
unsigned int window_floated_pane_number(void)
{
    // the floated tool is among the tools
    return 1u + ((cli_view_panes()->floated >= 0) ? (unsigned int)cli_view_panes()->floated : 0u);
}

void gui_window_floated_want(const GuiWindowDialogWantCfg *args)
{
    const int scale = args->scale;
    *args->width_pointer = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                    .pixels = (int)GUI_FLOATED_WIDTH, .scale = scale);
    *args->height_pointer = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                     .pixels = (int)GUI_FLOATED_HEIGHT, .scale = scale);
}

void gui_window_floated_hits(const GuiWindowHitsCfg *args)
{
    ViewHits *const hits = args->hits;
    hits->width = s_floated.width;
    hits->height = s_floated.height;
    hits->border = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .pixels = BORDER);
    hits->minimize = (Rect){0, 0, 0, 0};
    hits->maximize = (Rect){0, 0, 0, 0};
    hits->close = (Rect){0, 0, 0, 0};
    // the close mark takes its presses, and the rest of the pane's title row moves the window
    hits->client[0] = window_floated_close_rect();
    hits->clients = 1u;
    // a client's side is far inside what an int represents
    hits->caption = (Rect){0, 0, (int)s_floated.width,
                           EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .pixels = GUI_PANE_SIDE_HEAD)};
}

unsigned int gui_window_floated_hit(const GuiWindowInputCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_floated.hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = args->input->x,
                      .y = args->input->y);
}

// the terminal's title row, its name in the face of a pane's head, and its tabs and screens under it
EMBED_INLINE void window_floated_terminal_draw(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const WindowFrame *const frame = &s_floated.frame;
    // the caller drew no floated tool below 0, and the read keeps the place inside the tools as
    // window_floated_pane_number does
    const unsigned int tool = (cli_view_panes()->floated >= 0) ? (unsigned int)cli_view_panes()->floated : 0u;
    const char *const title = command_line_message(cli_view_tools[tool].label);
    const int head = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .pixels = GUI_PANE_SIDE_HEAD);
    const unsigned int size =
        (unsigned int)EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .pixels = (int)GUI_PANE_SIDE_HEAD_SIZE);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg,
                     .raster = EMBED_CALL(gui_floated_raster.raster, FloatedRasterCfg), .face = FACE_HEAD, .size = size,
                     .x_f32 = (float)EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .pixels = 15),
                     .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = FACE_HEAD, .size = size, .top = 0,
                                     .pixel_height = head),
                     .text = title, .length = cellul.len(&(CatenaFinitaCfg){.src = title, .cap = 64ULL}),
                     .color = window->palette->text_2, .clip = frame->inside);
    EMBED_CALL(gui_terminal.draw, GuiTerminalCfg, .frame = frame,
               .raster = EMBED_CALL(gui_floated_raster.raster, FloatedRasterCfg), .palette = window->palette);
}

// The title row: the name of the tab on display, in the face of a pane's head, as the floated terminal names itself
EMBED_INLINE void window_floated_part_title(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    const int displayed = editor_view_displayed();
    char path[PATH_MAX_LEN];
    // the view on display is not negative, as tested
    const char *const name =
        (displayed >= 0) ? view_name_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = path}) : EMBED_NULL;
    if (name == EMBED_NULL)
    {
        return;
    }
    const int head =
        EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_PANE_SIDE_HEAD, .scale = s_floated.scale);
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size = (unsigned int)EMBED_CALL(
        window_frame_pixels.scale, FramePixelsCfg, .pixels = (int)GUI_PANE_SIDE_HEAD_SIZE, .scale = s_floated.scale);
    (void)EMBED_CALL(
        glyphs_face_size.text_draw, GlyphsFaceSizeCfg,
        .raster = EMBED_CALL(gui_floated_raster.raster, FloatedRasterCfg), .face = FACE_HEAD, .size = size,
        .x_f32 = (float)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 15, .scale = s_floated.scale),
        .y = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .face = FACE_HEAD, .size = size, .top = 0,
                        .pixel_height = head),
        .text = name, .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = PATH_MAX_LEN}),
        .color = window->palette->text_2, .clip = s_floated.frame.inside);
}

// the title row, then the view over the editor or the preview under it
static void window_floated_part_draw(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    Raster *const raster = EMBED_CALL(gui_floated_raster.raster, FloatedRasterCfg);
    EMBED_CALL(window_floated_part_title, GuiWindowCtx, .window_read = window);
    if (cli_view_panes()->part == CLI_VIEW_FLOATED_WORK)
    {
        EMBED_CALL(window_work.draw, WorkCfg, .work_read = gui_work.view(), .frame = &s_floated.frame, .raster = raster,
                   .palette = window->palette);
        return;
    }
    EMBED_CALL(gui_preview.draw, GuiPreviewCfg, .raster = raster, .palette = window->palette,
               .frame = &s_floated.frame);
}

void window_floated_draw(const GuiWindowCtx *args)
{
    const WindowWindow *const window = args->window_read;
    Raster *const raster = EMBED_CALL(gui_floated_raster.raster, FloatedRasterCfg);
    const GuiPaneTable *const table = window_floated_table();
    const int terminal = window_floated_terminal();
    const int part = cli_view_panes()->part != CLI_VIEW_FLOATED_TOOL;
    // a floated tool is among the tools, and the draw below names it by its place
    if ((raster->pixels == EMBED_NULL) ||
        (!part && ((cli_view_panes()->floated < 0) || ((table == EMBED_NULL) && !terminal))))
    {
        return;
    }
    const WindowFrame *const frame = &s_floated.frame;
    const Palette *const palette = window->palette;
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster, .rect = frame->inside,
               .color = palette->surface);
    if (part)
    {
        EMBED_CALL(window_floated_part_draw, GuiWindowCtx, .window_read = window);
    }
    else if (terminal)
    {
        EMBED_CALL(window_floated_terminal_draw, GuiWindowCtx, .window_read = window);
    }
    else
    {
        // the tool's place, read past the test above
        const unsigned int tool = (unsigned int)cli_view_panes()->floated;
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = table, .pane_number = window_floated_pane_number(),
                   .frame = frame, .raster = raster, .palette = palette,
                   .title = command_line_message(cli_view_tools[tool].label),
                   .tree = (window->title != EMBED_NULL) ? window->title : "",
                   .cursor_line = (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != EMBED_NULL)
                                      ? EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->cursor.line
                                      : 0ULL);
    }
    // the close mark: two diagonals in the middle of its box, brighter under the pointer
    const Rect close = window_floated_close_rect();
    const int side = EMBED_CALL(window_floated_pixels, WindowFloatedCtx, .pixels = GUI_FLOATED_CLOSE_SIDE);
    const int left = close.x + ((close.width - side) / 2);
    const int top = close.y + ((close.height - side) / 2);
    const Color color = EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = close, .x = s_floated.pointer.x,
                                   .y = s_floated.pointer.y) &&
                                s_floated.pointer.shown
                            ? palette->hover
                            : palette->text_2;
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = raster, .x0 = left, .y0 = top, .x1 = left + side,
               .y1 = top + side, .color = color);
    EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = raster, .x0 = left + side, .y0 = top, .x1 = left,
               .y1 = top + side, .color = color);
}

void gui_floated_layout(const GuiFloatedCfg *args)
{
    window_floated_frame();
    if (args->part)
    {
        window_floated_part_frame();
    }
}
