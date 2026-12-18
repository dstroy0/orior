// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_dialog.c: the dialog's system window on the view's thread. It holds the dialog's raster and lattice, and
// passes each input to the dialog part (parts/dialog.c). It sends the answer to the kept command of the interface, or
// keeps it for the caller. The view opens the window modal over its owner while the dialog shows, and closes it after
// (thread.c)
#include "../../../includes/machine/reach.h"
#include "../../../includes/messages/messages.h"
#include "window_internal.h"

typedef struct
{
    WindowWindow *window;
    const DialogChange *change;
} WindowDialogCtx;

int gui_window_dialog_ask(const GuiWindowDialogAskCfg *args)
{
    WindowWindow *const window = args->window;
    if (window->dialog.displayed || (args->owner >= VIEW_SURFACES) || (args->owner == VIEW_DIALOG))
    {
        return 0;
    }
    if (!EMBED_CALL(dialog_asking.ask, DialogAskCfg, .dialog = &window->dialog, .title = args->title,
                    .body = args->body, .labels = args->labels, .count = args->count, .preferred = args->preferred,
                    .error = args->error))
    {
        return 0;
    }
    window->dialog_owner = args->owner;
    window->dialog_held = args->held;
    window->dialog_answer = (DialogChange){DIALOG_NOTHING, DIALOG_BUTTONS_MAX};
    window->dialog_pending = 1;
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &window->dialog_ground, .paused = 0,
               .now_ms = clock_milliseconds());
    return 1;
}

void gui_window_dialog_want(const GuiWindowDialogWantCfg *args)
{
    EMBED_CALL(dialog_wanting.want, DialogWantCfg, .dialog_read = &args->window->dialog,
               .glyphs = &args->window->glyphs, .scale = args->window->system_scale,
               .width_pointer = args->width_pointer, .height_pointer = args->height_pointer);
}

// The dialog's answer taken: the command that waits answered with the pressed button's label, or refused for a close.
// Else the answer stays for the caller. The lattice stops while no dialog shows
EMBED_INLINE void window_dialog_answered(const WindowDialogCtx *args)
{
    WindowWindow *const window = args->window;
    const DialogChange *const change = args->change;
    window->dialog_answer = *change;
    if (window->dialog_held)
    {
        window->dialog_held = 0;
        if (change->type == DIALOG_ANSWERED)
        {
            reach_held_answer(&(ReachCfg){.done = 1, .text = window->dialog.label[change->button]});
        }
        else
        {
            reach_held_answer(
                &(ReachCfg){.done = 0, .text = command_line_message("window-dialog.dialog-closed-no-answer")});
        }
    }
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &window->dialog_ground, .paused = 1,
               .now_ms = clock_milliseconds());
}

// a change the dialog answered: a new frame owed, and the answer taken where the dialog ended
EMBED_INLINE void window_dialog_changed(const WindowDialogCtx *args)
{
    const unsigned int type = args->change->type;
    if (type == DIALOG_NOTHING)
    {
        return;
    }
    args->window->dialog_pending = 1;
    if ((type == DIALOG_ANSWERED) || (type == DIALOG_CLOSED))
    {
        // the dialog's window closed sends no leave: its pointer goes off with the window, and the main window's
        // pointer follows the next move
        Pointer *const pointer = &args->window->dialog_pointer;
        (void)EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = pointer, .x = pointer->x,
                         .y = pointer->y, .shape = pointer->shape, .shown = 0);
        EMBED_CALL(window_dialog_answered, WindowDialogCtx, .window = args->window, .change = args->change);
    }
}

void gui_window_dialog_resize(const GuiWindowWidthCfg *args)
{
    WindowWindow *const window = args->window;
    const unsigned int width = args->width;
    const unsigned int height = args->height;
    window->dialog_system_scale = args->system_scale;
    EMBED_CALL(dialog_width.resize, DialogWidthCfg, .dialog = &window->dialog, .glyphs = &window->glyphs,
               .width = width, .height = height, .scale = args->system_scale);
    window->dialog_pending = 1;
    // The raster's pixels are for as long as the view does, as the system shows them again each time it paints.
    // The window makes them once, with room for the largest monitor
    if (window->dialog_raster.pixels == NULL)
    {
        const unsigned int max_width = (width > window->display_width) ? width : window->display_width;
        const unsigned int max_height = (height > window->display_height) ? height : window->display_height;
        if (!EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &window->dialog_raster, .width = max_width,
                        .height = max_height, .part = BLOCK_DIALOG) ||
            !EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &window->dialog_ground_raster,
                        .width = max_width, .height = max_height, .part = BLOCK_DIALOG_GROUND) ||
            !EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &window->dialog_ground_next,
                        .width = max_width, .height = max_height, .part = BLOCK_DIALOG_GROUND, .segment = 1u))
        {
            return;
        }
        window->dialog_capacity = (unsigned long long)max_width * max_height;
    }
    if (((unsigned long long)width * height) > window->dialog_capacity)
    {
        return;
    }
    window->dialog_raster.width = width;
    window->dialog_raster.height = height;
    window->dialog_ground_raster.width = width;
    window->dialog_ground_raster.height = height;
    window->dialog_ground_next.width = width;
    window->dialog_ground_next.height = height;
    EMBED_CALL(window_ground_settled, GuiWindowCtx, .ground = &window->dialog_ground);
    (void)EMBED_CALL(window_background_raster.layout, BackgroundRasterCfg, .now_ms = clock_milliseconds(),
                     .background_fill = &window->dialog_ground, .raster = &window->dialog_ground_raster,
                     .raster_next = &window->dialog_ground_next, .width = width, .height = height,
                     .scale = args->system_scale, .palette = window->palette);
}

void gui_window_dialog_hits(const GuiWindowHitsCfg *args)
{
    const Dialog *const dialog = &args->window->dialog;
    ViewHits *const hits = args->hits;
    hits->width = dialog->width;
    hits->height = dialog->height;
    // the dialog keeps the size it opened at, and it has no border to drag
    hits->border = 0;
    hits->minimize = (Rect){0, 0, 0, 0};
    hits->maximize = (Rect){0, 0, 0, 0};
    hits->close = (Rect){0, 0, 0, 0};
    // The close mark and each button take their presses. The rest of the head band moves the window
    hits->client[0] = EMBED_CALL(window_dialog_read.close_rect, DialogReadCfg, .dialog_read = dialog);
    hits->clients = 1u;
    for (unsigned int at = 0u; (at < dialog->buttons) && (hits->clients < WINDOW_HIT_CLIENTS); at += 1u)
    {
        hits->client[hits->clients] =
            EMBED_CALL(window_dialog_read.button_rect, DialogReadCfg, .dialog_read = dialog, .at = at);
        hits->clients += 1u;
    }
    hits->caption = EMBED_CALL(window_dialog_read.head_rect, DialogReadCfg, .dialog_read = dialog);
}

unsigned int gui_window_dialog_hit(const GuiWindowInputCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_dialog_hits_table.hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return cli_view_hit_of(&(CliViewThreadCfg){.hits = &hits, .x = args->input->x, .y = args->input->y});
}

void gui_window_dialog_draw(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    window->dialog_pending = 0;
    if (window->dialog_raster.pixels == NULL)
    {
        return;
    }
    // the lattice under the panes where the window positioned it at the dialog's size, else the deep color
    const Raster *const ground = &window->dialog_ground.raster;
    const int positioned = window->dialog_ground.positioned && (ground->pixels != NULL) &&
                           (ground->width == window->dialog_raster.width) &&
                           (ground->height == window->dialog_raster.height);
    EMBED_CALL(dialog_drawing.draw, DialogDrawCfg, .dialog_read = &window->dialog,
               .raster = &window->dialog_raster, .glyphs = &window->glyphs, .palette = window->palette,
               .ground = positioned ? ground : NULL);
}

void gui_window_dialog_close(const GuiWindowCfg *args)
{
    WindowWindow *const window = args->window;
    if (!window->dialog.displayed)
    {
        return;
    }
    window->dialog.displayed = 0;
    const DialogChange closed = {DIALOG_CLOSED, DIALOG_BUTTONS_MAX};
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .window = window, .change = &closed);
}

static void window_dialog_move(const InputHandlerCfg *args)
{
    DialogChange change;
    EMBED_CALL(dialog_point.move, DialogPointCfg, .dialog = &args->window->dialog, .x = args->input->x,
               .y = args->input->y, .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .window = args->window, .change = &change);
}

static void window_dialog_press(const InputHandlerCfg *args)
{
    if (args->input->button != BUTTON_LEFT)
    {
        return;
    }
    DialogChange change;
    EMBED_CALL(dialog_point.press, DialogPointCfg, .dialog = &args->window->dialog, .x = args->input->x,
               .y = args->input->y, .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .window = args->window, .change = &change);
}

static void window_dialog_release(const InputHandlerCfg *args)
{
    if (args->input->button != BUTTON_LEFT)
    {
        return;
    }
    DialogChange change;
    EMBED_CALL(dialog_point.release, DialogPointCfg, .dialog = &args->window->dialog, .x = args->input->x,
               .y = args->input->y, .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .window = args->window, .change = &change);
}

static void window_dialog_leave(const InputHandlerCfg *args)
{
    DialogChange change;
    EMBED_CALL(dialog_point.move, DialogPointCfg, .dialog = &args->window->dialog, .x = -1, .y = -1,
               .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .window = args->window, .change = &change);
}

static void window_dialog_key(const InputHandlerCfg *args)
{
    DialogChange change;
    EMBED_CALL(dialog_keys.key, DialogKeyCfg, .dialog = &args->window->dialog, .name = args->input->name,
               .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .window = args->window, .change = &change);
}

// the focus come to the dialog or gone from it: the signal on its border and on the button with the keys follows it
static void window_dialog_focus(const InputHandlerCfg *args)
{
    args->window->dialog.focused = 1;
    args->window->dialog_pending = 1;
}

static void window_dialog_blur(const InputHandlerCfg *args)
{
    args->window->dialog.focused = 0;
    args->window->dialog_pending = 1;
}

static const InputHandlers s_dialog_handlers = {{[INPUT_MOVED] = window_dialog_move,
                                                    [INPUT_DOWN] = window_dialog_press,
                                                    [INPUT_UP] = window_dialog_release,
                                                    [INPUT_LEFT] = window_dialog_leave,
                                                    [INPUT_KEY] = window_dialog_key,
                                                    [INPUT_FOCUS] = window_dialog_focus,
                                                    [INPUT_BLUR] = window_dialog_blur}};

void gui_window_dialog_input(const GuiWindowInputTypeCfg *args)
{
    EMBED_CALL(input_event.handle, InputEventCfg, .handlers = &s_dialog_handlers, .window = args->window,
               .input = args->input);
    // the pointer is on a surface of its own: its move draws nothing on the dialog's frame
    (void)EMBED_CALL(gui_window_pointer_table.surface, GuiWindowPointerCfg, .pointer = &args->window->dialog_pointer,
                     .input = args->input,
                     .hit = EMBED_CALL(gui_window_dialog_input_hit.hit, GuiWindowInputCfg, .window_read = args->window,
                                       .input = args->input));
}
