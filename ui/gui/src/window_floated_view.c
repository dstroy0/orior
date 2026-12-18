// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_floated_view.c: the view over the editor or the preview in the floated window, as View, Float names it. The
// main window then shows the text, or the editor with no preview beside it. The floated window draws the view or the
// preview in its client under its title row, which names the tab on display.
//
// The view stays the one view of the work host. Each view that opens over the editor opens in the floated window
// while the view floats. Each input goes to the view or to the preview as the main window sends it to them. A key or
// typed text that the view passes goes on to the main window. Thus undo and the keys of the text work there. The
// close mark or the system's close puts the view or the preview back in the main window (window_floated.c)
#include "window_internal.h"

// the host of the main window's editor while the view floats, which holds no view
static GuiWork s_work_away;

int gui_window_floated_open(const GuiWindowCfg *args)
{
    return (args->window->floated_tool != GUI_SIDE_MENU_NONE) || (args->window->floated_part != GUI_FLOATED_TOOL);
}

// The view or the preview takes the client under the title row, as the editor's rect and the preview's rect. The
// preview shows as it shows beside the text
void window_floated_part_frame(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiFrame *const frame = &window->floated_frame;
    const int title = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_PANE_SIDE_HEAD,
                                 .scale = window->floated_scale);
    const int below = (frame->inside.height > title) ? (frame->inside.height - title) : 0;
    const GuiRect part = {0, title, frame->inside.width, below};
    frame->editor = part;
    frame->preview = part;
    frame->preview_mode = GUI_FRAME_PREVIEW_BESIDE;
}

GuiWork *window_work_here(const GuiWindowCtx *args)
{
    return (args->window_read->floated_part == GUI_FLOATED_WORK) ? &s_work_away : &g_window_work;
}

// The part `at` floated, or none where `at` is GUI_FLOATED_TOOL. A floated tool goes back to the main window first. A
// preview whose mode is off shows beside the text as it floats, and so it shows again there as it goes back. The main
// window lays out its preview again at its next step
void window_floated_part_set(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (window->floated_tool != GUI_SIDE_MENU_NONE)
    {
        EMBED_CALL(window_floated_set, GuiWindowCtx, .window = window, .at = g_gui_tools_count);
    }
    if ((args->at == GUI_FLOATED_PREVIEW) &&
        (EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = cli_clock_milliseconds()) == CLI_PREVIEW_OFF))
    {
        EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "beside");
    }
    window->floated_part = args->at;
    window->floated_dragged = 0u;
    EMBED_CALL(window_floated_layout, GuiWindowCtx, .window = window);
    window->floated_pending = 1;
    window->pending = 1;
}

// The title row: the name of the tab on display, in the face of a pane's head, as the floated terminal names itself
EMBED_INLINE void window_floated_part_title(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const int displayed = cli_view_displayed();
    char path[CLI_PATH_MAX_LEN];
    // the view on display is not negative, as tested
    const char *const name =
        (displayed >= 0) ? cli_view_name_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = path}) : NULL;
    if (name == NULL)
    {
        return;
    }
    const int head = EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_PANE_SIDE_HEAD,
                                .scale = window->floated_scale);
    // a text size is far inside an int and stays positive at any scale
    const unsigned int size =
        (unsigned int)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = (int)GUI_PANE_SIDE_HEAD_SIZE,
                                 .scale = window->floated_scale);
    (void)EMBED_CALL(gui_glyphs_face_size.text_draw, GuiGlyphsFaceSizeCfg, .raster = &window->floated_raster,
                     .glyphs = &window->glyphs, .face = GUI_FACE_HEAD, .size = size,
                     .x_f32 = (float)EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = 15,
                                                .scale = window->floated_scale),
                     .y = EMBED_CALL(gui_glyphs_face.baseline, GuiGlyphsFaceCfg, .glyphs_read = &window->glyphs,
                                     .face = GUI_FACE_HEAD, .size = size, .top = 0, .pixel_height = head),
                     .text = name, .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_PATH_MAX_LEN}),
                     .color = window->palette->text_2, .clip = window->floated_frame.inside);
}

// the title row, then the view over the editor or the preview under it
void window_floated_part_draw(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    EMBED_CALL(window_floated_part_title, GuiWindowCtx, .window = window);
    if (window->floated_part == GUI_FLOATED_WORK)
    {
        EMBED_CALL(gui_work.draw, GuiWorkCfg, .work_read = &g_window_work, .frame = &window->floated_frame,
                   .raster = &window->floated_raster, .glyphs = &window->glyphs, .icons = &window->icons,
                   .palette = window->palette);
        return;
    }
    EMBED_CALL(gui_preview.draw, GuiPreviewCfg, .raster = &window->floated_raster, .glyphs = &window->glyphs,
               .palette = window->palette, .frame = &window->floated_frame);
}

// The answer of the view to an input. Where the view moved the cursor of the tab's view, or changed its text, the
// window takes the tab's view anew
EMBED_INLINE void window_floated_part_answered(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if ((args->at == GUI_WORK_CURSOR) || (args->at == GUI_WORK_EDITED))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = args->at == GUI_WORK_EDITED);
    }
    window->pending = 1;
    window->floated_pending = 1;
}

// a move of the pointer while a press on the view holds goes to the view
static void window_floated_part_move(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    if ((window->floated_dragged != 0u) && (window->floated_part == GUI_FLOATED_WORK))
    {
        EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .window = window,
                   .at = EMBED_CALL(gui_work.moved, GuiWorkCfg, .work = &g_window_work, .frame = &window->floated_frame,
                                    .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y,
                                    .mods = args->input->mods));
    }
    // the close mark brightens and dims as the pointer comes and goes
    window->floated_pending = 1;
}

// A press on the preview gives the focus to its game, and opens a link as the main window opens it
EMBED_INLINE void window_floated_preview_press(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiFrame *const frame = &window->floated_frame;
    EMBED_CALL(cli_preview_game.focus, CliPreviewGameCfg,
               .focused = EMBED_CALL(gui_raster_rect.rect_holds, GuiRasterRectCfg, .rect = frame->preview, .x = args->x,
                                     .y = args->y));
    CliPreviewOpen open;
    const unsigned int target =
        EMBED_CALL(gui_preview.press, GuiPreviewCfg, .frame = frame, .x = args->x, .y = args->y, .open_out = &open);
    if (target == CLI_PREVIEW_OPEN_FILE)
    {
        const CliPosition place = {open.line, 0ULL};
        EMBED_CALL(window_file_open, GuiWindowCtx, .window = window, .name = open.path,
                   .place = open.placed ? &place : NULL);
    }
    else if (target == CLI_PREVIEW_OPEN_PLACE)
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0);
    }
    window->pending = 1;
    window->floated_pending = 1;
}

// A press of the right button on the view, where the view takes it, holds the view until the release of the right
// button. Each move goes to the view
EMBED_INLINE void window_floated_part_right_press(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const unsigned int index =
        EMBED_CALL(gui_work.hit, GuiWorkCfg, .work_read = &g_window_work, .frame = &window->floated_frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    const unsigned int answer =
        EMBED_CALL(gui_work.right_press, GuiWorkCfg, .work = &g_window_work, .frame = &window->floated_frame,
                   .glyphs = &window->glyphs, .index = index, .x = args->input->x, .y = args->input->y,
                   .mods = args->input->mods, .clicks = 1u);
    if (answer != GUI_WORK_PASSED)
    {
        window->floated_dragged = GUI_FLOATED_HELD_RIGHT;
        EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .window = window, .at = answer);
    }
}

// A press of the left button on the view holds it until the release, and each move goes to it. A press on the preview
// goes to the preview
static void window_floated_part_press(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    if ((args->input->button == GUI_BUTTON_RIGHT) && (window->floated_part == GUI_FLOATED_WORK) &&
        (window->floated_dragged == 0u))
    {
        EMBED_CALL(window_floated_part_right_press, GuiWindowCtx, .window = window, .input = args->input);
        return;
    }
    if (args->input->button != GUI_BUTTON_LEFT)
    {
        return;
    }
    if (window->floated_part == GUI_FLOATED_PREVIEW)
    {
        EMBED_CALL(window_floated_preview_press, GuiWindowCtx, .window = window, .x = args->input->x,
                   .y = args->input->y);
        return;
    }
    EMBED_CALL(window_clicks_counted, GuiWindowCtx, .window = window, .input = args->input);
    const unsigned int index =
        EMBED_CALL(gui_work.hit, GuiWorkCfg, .work_read = &g_window_work, .frame = &window->floated_frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    if (index == GUI_WORK_OUTSIDE)
    {
        return;
    }
    const int answer = EMBED_CALL(gui_work.press, GuiWorkCfg, .work = &g_window_work, .frame = &window->floated_frame,
                                  .glyphs = &window->glyphs, .index = index, .x = args->input->x, .y = args->input->y,
                                  .mods = args->input->mods, .clicks = window->clicks);
    window->floated_dragged = 1u;
    // an answer is one of the five of work.h, and not negative
    EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .window = window, .at = (unsigned int)answer);
}

// The release of the button that holds the view ends the hold. The release of another button does nothing
static void window_floated_part_release(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    const unsigned int held = (args->input->button == GUI_BUTTON_RIGHT) ? GUI_FLOATED_HELD_RIGHT : 1u;
    if (window->floated_dragged != held)
    {
        return;
    }
    if (window->floated_part == GUI_FLOATED_WORK)
    {
        EMBED_CALL(gui_work.released, GuiWorkCfg, .work = &g_window_work, .frame = &window->floated_frame,
                   .glyphs = &window->glyphs, .x = args->input->x, .y = args->input->y);
    }
    window->floated_dragged = 0u;
}

// the wheel turns the rows of the view, or the items of the preview with the view beside them led along
static void window_floated_part_wheel(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    if (window->floated_part == GUI_FLOATED_WORK)
    {
        window->floated_pending = EMBED_CALL(gui_work.wheel, GuiWorkCfg, .work = &g_window_work,
                                             .frame = &window->floated_frame, .glyphs = &window->glyphs,
                                             .x = args->input->x, .y = args->input->y, .rows = args->input->rows) ||
                                  window->floated_pending;
        return;
    }
    if (EMBED_CALL(gui_preview.wheel, GuiPreviewCfg, .frame = &window->floated_frame, .rows = args->input->rows))
    {
        EMBED_CALL(window_view_take, GuiWindowCtx, .window = window, .edited = 0);
        window->floated_pending = 1;
    }
}

// the view takes its keys, and each key that it passes goes on to the main window
static void window_floated_part_key(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    const int answer =
        (window->floated_part == GUI_FLOATED_WORK)
            ? EMBED_CALL(gui_work.key, GuiWorkCfg, .work = &g_window_work, .frame = &window->floated_frame,
                         .glyphs = &window->glyphs, .name = args->input->name)
            : 0;
    if (answer != 0)
    {
        // an answer is one of the five of work.h, and not negative
        EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .window = window, .at = (unsigned int)answer);
        return;
    }
    window_key(args);
}

// the view takes its typed text, and text that it passes goes on to the main window
static void window_floated_part_text(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    const int answer =
        (window->floated_part == GUI_FLOATED_WORK)
            ? EMBED_CALL(gui_work.text, GuiWorkCfg, .work = &g_window_work, .frame = &window->floated_frame,
                         .glyphs = &window->glyphs, .text = args->input->text, .length = args->input->size)
            : 0;
    if (answer != 0)
    {
        // an answer is one of the five of work.h, and not negative
        EMBED_CALL(window_floated_part_answered, GuiWindowCtx, .window = window, .at = (unsigned int)answer);
        return;
    }
    window_text(args);
}

// the pointer gone off the window: the close mark dims
static void window_floated_part_leave(const GuiInputHandlerCfg *args)
{
    args->window->floated_pending = 1;
}

static void window_floated_part_focus(const GuiInputHandlerCfg *args)
{
    args->window->floated_focused = args->input->type == GUI_INPUT_FOCUS;
    args->window->floated_pending = 1;
}

static const GuiInputHandlers s_part_handlers = {{[GUI_INPUT_MOVED] = window_floated_part_move,
                                                  [GUI_INPUT_DOWN] = window_floated_part_press,
                                                  [GUI_INPUT_UP] = window_floated_part_release,
                                                  [GUI_INPUT_WHEEL] = window_floated_part_wheel,
                                                  [GUI_INPUT_KEY] = window_floated_part_key,
                                                  [GUI_INPUT_TEXT] = window_floated_part_text,
                                                  [GUI_INPUT_LEFT] = window_floated_part_leave,
                                                  [GUI_INPUT_FOCUS] = window_floated_part_focus,
                                                  [GUI_INPUT_BLUR] = window_floated_part_focus}};

// The input of the floated view or preview. The game of the floated preview takes its keys, its text and its pads
// while it has the focus
void window_floated_part_input(const GuiWindowCtx *args)
{
    if ((args->window->floated_part == GUI_FLOATED_PREVIEW) &&
        EMBED_CALL(cli_preview_game.input, CliPreviewGameCfg, .input = args->input))
    {
        return;
    }
    EMBED_CALL(gui_input_event.handle, GuiInputEventCfg, .handlers = &s_part_handlers, .window = args->window,
               .input = args->input);
}
