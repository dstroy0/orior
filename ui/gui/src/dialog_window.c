// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dialog_window.c: the dialog's system window, its state and the calls of dialog_window.h. Each call of this file
// reads and writes the state
#include "dialog_window.h"
#include "../../../includes/base/system_calls/system_calls.h"
#include "../../../includes/program/command_line/command_line.h"
#include "../../../includes/program/machine/reach.h"
#include "../../../includes/text/messages/messages.h"
#include "../../../includes/window/block.h"
#include "../../../includes/window/chrome.h"
#include "../../../includes/window/window_calls.h"
#include "../../../includes/window/window_ground.h"
#include "window.h"

// The dialog's system window. Each call of this file reads and writes it
static DialogWindow s_dialog_window;

int dialog_window_init(const DialogWindowCfg *args)
{
    (void)args;
    EMBED_CALL(window_pointer.init, PointerCfg, .pointer = &s_dialog_window.pointer);
    if (!EMBED_CALL(window_background.init, BackgroundCfg, .background_fill = &s_dialog_window.ground,
                    .now_ms = clock_milliseconds()))
    {
        return 0;
    }
    // the dialog's lattice is still until its window shows
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &s_dialog_window.ground, .paused = 1,
               .now_ms = clock_milliseconds());
    EMBED_CALL(window_dialog.init, DialogCfg, .dialog = &s_dialog_window.dialog);
    return 1;
}

void dialog_window_free(const DialogWindowCfg *args)
{
    (void)args;
    // no paint draws into the ground as the window lets its rasters go
    EMBED_CALL(window_ground.settled, WindowGroundCfg, .ground = &s_dialog_window.ground);
    s_dialog_window.raster = (Raster){0};
    EMBED_CALL(window_background.free, BackgroundCfg, .background_fill = &s_dialog_window.ground,
               .now_ms = clock_milliseconds());
    s_dialog_window.ground_raster = (Raster){0};
    s_dialog_window.ground_next = (Raster){0};
}

void dialog_window_tick(const DialogWindowCfg *args)
{
    if (s_dialog_window.dialog.displayed)
    {
        s_dialog_window.pending = EMBED_CALL(window_ground.tick, WindowGroundCfg, .palette = args->palette,
                                             .ground = &s_dialog_window.ground) ||
                                  s_dialog_window.pending;
    }
}

unsigned long long dialog_window_deadline_ms(const DialogWindowCfg *args)
{
    (void)args;
    return s_dialog_window.dialog.displayed
               ? EMBED_CALL(background_clock.next_deadline_ms, BackgroundClockCfg,
                            .background_fill = &s_dialog_window.ground, .now_ms = clock_milliseconds())
               : 0ULL;
}

void dialog_window_shown(const DialogWindowCfg *args)
{
    (void)args;
    s_dialog_window.pending =
        EMBED_CALL(window_ground.shown, WindowGroundCfg, .ground = &s_dialog_window.ground) || s_dialog_window.pending;
}

void dialog_window_owed(const DialogWindowCfg *args)
{
    (void)args;
    s_dialog_window.pending = 1;
}

DialogChange dialog_window_answer_take(const DialogWindowCfg *args)
{
    (void)args;
    const DialogChange answer = s_dialog_window.answer;
    s_dialog_window.answer = (DialogChange){DIALOG_NOTHING, DIALOG_BUTTONS_MAX};
    return answer;
}

const DialogWindow *dialog_window_read(const DialogWindowCfg *args)
{
    (void)args;
    return &s_dialog_window;
}

Pointer *dialog_window_pointer(const DialogWindowCfg *args)
{
    (void)args;
    return &s_dialog_window.pointer;
}

typedef struct
{
    const DialogChange *change;
} WindowDialogCtx;

int gui_window_dialog_ask(const GuiWindowDialogAskCfg *args)
{
    if (s_dialog_window.dialog.displayed || (args->owner >= VIEW_SURFACES) || (args->owner == VIEW_DIALOG))
    {
        return 0;
    }
    if (!EMBED_CALL(dialog_asking.ask, DialogAskCfg, .dialog = &s_dialog_window.dialog, .title = args->title,
                    .body = args->body, .labels = args->labels, .count = args->count, .preferred = args->preferred,
                    .error = args->error))
    {
        return 0;
    }
    s_dialog_window.owner = args->owner;
    s_dialog_window.held = args->held;
    s_dialog_window.answer = (DialogChange){DIALOG_NOTHING, DIALOG_BUTTONS_MAX};
    s_dialog_window.pending = 1;
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &s_dialog_window.ground, .paused = 0,
               .now_ms = clock_milliseconds());
    return 1;
}

void gui_window_dialog_want(const GuiWindowDialogWantCfg *args)
{
    EMBED_CALL(dialog_wanting.want, DialogWantCfg, .dialog_read = &s_dialog_window.dialog, .scale = args->scale,
               .width_pointer = args->width_pointer, .height_pointer = args->height_pointer);
}

// The dialog's answer taken: the command that waits answered with the pressed button's label, or refused for a close.
// Else the answer stays for the caller. The lattice stops while no dialog shows
EMBED_INLINE void window_dialog_answered(const WindowDialogCtx *args)
{
    const DialogChange *const change = args->change;
    s_dialog_window.answer = *change;
    if (s_dialog_window.held)
    {
        s_dialog_window.held = 0;
        if (change->type == DIALOG_ANSWERED)
        {
            reach_held_answer(&(ReachCfg){.done = 1, .text = s_dialog_window.dialog.label[change->button]});
        }
        else
        {
            reach_held_answer(
                &(ReachCfg){.done = 0, .text = command_line_message("window-dialog.dialog-closed-no-answer")});
        }
    }
    EMBED_CALL(window_background.pause, BackgroundCfg, .background_fill = &s_dialog_window.ground, .paused = 1,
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
    s_dialog_window.pending = 1;
    if ((type == DIALOG_ANSWERED) || (type == DIALOG_CLOSED))
    {
        // the dialog's window closed sends no leave: its pointer goes off with the window, and the main window's
        // pointer follows the next move
        Pointer *const pointer = &s_dialog_window.pointer;
        (void)EMBED_CALL(pointer_place_table.place, PointerPlaceCfg, .pointer = pointer, .x = pointer->x,
                         .y = pointer->y, .shape = pointer->shape, .shown = 0);
        EMBED_CALL(window_dialog_answered, WindowDialogCtx, .change = args->change);
    }
}

void gui_window_dialog_resize(const DialogWindowCfg *args)
{
    const unsigned int width = args->width;
    const unsigned int height = args->height;
    s_dialog_window.system_scale = args->system_scale;
    EMBED_CALL(dialog_width.resize, DialogWidthCfg, .dialog = &s_dialog_window.dialog, .width = width, .height = height,
               .scale = args->system_scale);
    s_dialog_window.pending = 1;
    // The raster's pixels are for as long as the view does, as the system shows them again each time it paints.
    // The window makes them once, with room for the largest monitor
    if (s_dialog_window.raster.pixels == EMBED_NULL)
    {
        const unsigned int max_width = (width > args->display_width) ? width : args->display_width;
        const unsigned int max_height = (height > args->display_height) ? height : args->display_height;
        if (!EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &s_dialog_window.raster, .width = max_width,
                        .height = max_height, .part = BLOCK_DIALOG) ||
            !EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &s_dialog_window.ground_raster, .width = max_width,
                        .height = max_height, .part = BLOCK_DIALOG_GROUND) ||
            !EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &s_dialog_window.ground_next, .width = max_width,
                        .height = max_height, .part = BLOCK_DIALOG_GROUND, .segment = 1u))
        {
            return;
        }
        s_dialog_window.capacity = (unsigned long long)max_width * max_height;
    }
    if (((unsigned long long)width * height) > s_dialog_window.capacity)
    {
        return;
    }
    s_dialog_window.raster.width = width;
    s_dialog_window.raster.height = height;
    s_dialog_window.ground_raster.width = width;
    s_dialog_window.ground_raster.height = height;
    s_dialog_window.ground_next.width = width;
    s_dialog_window.ground_next.height = height;
    EMBED_CALL(window_ground.settled, WindowGroundCfg, .ground = &s_dialog_window.ground);
    (void)EMBED_CALL(window_background_raster.layout, BackgroundRasterCfg, .now_ms = clock_milliseconds(),
                     .background_fill = &s_dialog_window.ground, .raster = &s_dialog_window.ground_raster,
                     .raster_next = &s_dialog_window.ground_next, .width = width, .height = height,
                     .scale = args->system_scale, .palette = args->palette);
}

void gui_window_dialog_hits(const DialogWindowCfg *args)
{
    const Dialog *const dialog = &s_dialog_window.dialog;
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

unsigned int gui_window_dialog_hit(const DialogWindowCfg *args)
{
    Rect client[WINDOW_HIT_CLIENTS];
    ViewHits hits = {.client = client};
    EMBED_CALL(gui_window_dialog_table.hits, DialogWindowCfg, .hits = &hits);
    return EMBED_CALL(window_chrome.hit_of, WindowChromeCfg, .hits_read = &hits, .x = args->input->x,
                      .y = args->input->y);
}

void gui_window_dialog_draw(const DialogWindowCfg *args)
{
    s_dialog_window.pending = 0;
    if (s_dialog_window.raster.pixels == EMBED_NULL)
    {
        return;
    }
    // the lattice under the panes where the window positioned it at the dialog's size, else the deep color
    const Raster *const ground = &s_dialog_window.ground.raster;
    const int positioned = s_dialog_window.ground.positioned && (ground->pixels != EMBED_NULL) &&
                           (ground->width == s_dialog_window.raster.width) &&
                           (ground->height == s_dialog_window.raster.height);
    EMBED_CALL(dialog_drawing.draw, DialogDrawCfg, .dialog_read = &s_dialog_window.dialog,
               .raster = &s_dialog_window.raster, .palette = args->palette, .ground = positioned ? ground : EMBED_NULL);
}

void gui_window_dialog_close(const DialogWindowCfg *args)
{
    if (!s_dialog_window.dialog.displayed)
    {
        return;
    }
    s_dialog_window.dialog.displayed = 0;
    const DialogChange closed = {DIALOG_CLOSED, DIALOG_BUTTONS_MAX};
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .change = &closed);
}

static void window_dialog_move(const InputHandlerCfg *args)
{
    DialogChange change;
    EMBED_CALL(dialog_point.move, DialogPointCfg, .dialog = &s_dialog_window.dialog, .x = args->input->x,
               .y = args->input->y, .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .change = &change);
}

static void window_dialog_press(const InputHandlerCfg *args)
{
    if (args->input->button != BUTTON_LEFT)
    {
        return;
    }
    DialogChange change;
    EMBED_CALL(dialog_point.press, DialogPointCfg, .dialog = &s_dialog_window.dialog, .x = args->input->x,
               .y = args->input->y, .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .change = &change);
}

static void window_dialog_release(const InputHandlerCfg *args)
{
    if (args->input->button != BUTTON_LEFT)
    {
        return;
    }
    DialogChange change;
    EMBED_CALL(dialog_point.release, DialogPointCfg, .dialog = &s_dialog_window.dialog, .x = args->input->x,
               .y = args->input->y, .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .change = &change);
}

static void window_dialog_leave(const InputHandlerCfg *args)
{
    DialogChange change;
    EMBED_CALL(dialog_point.move, DialogPointCfg, .dialog = &s_dialog_window.dialog, .x = -1, .y = -1,
               .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .change = &change);
}

static void window_dialog_key(const InputHandlerCfg *args)
{
    DialogChange change;
    EMBED_CALL(dialog_keys.key, DialogKeyCfg, .dialog = &s_dialog_window.dialog, .name = args->input->name,
               .change = &change);
    EMBED_CALL(window_dialog_changed, WindowDialogCtx, .change = &change);
}

// the focus come to the dialog or gone from it: the signal on its border and on the button with the keys follows it
static void window_dialog_focus(const InputHandlerCfg *args)
{
    s_dialog_window.dialog.focused = 1;
    s_dialog_window.pending = 1;
}

static void window_dialog_blur(const InputHandlerCfg *args)
{
    s_dialog_window.dialog.focused = 0;
    s_dialog_window.pending = 1;
}

static const InputHandlers s_dialog_handlers = {{[INPUT_MOVED] = window_dialog_move,
                                                 [INPUT_DOWN] = window_dialog_press,
                                                 [INPUT_UP] = window_dialog_release,
                                                 [INPUT_LEFT] = window_dialog_leave,
                                                 [INPUT_KEY] = window_dialog_key,
                                                 [INPUT_FOCUS] = window_dialog_focus,
                                                 [INPUT_BLUR] = window_dialog_blur}};

void gui_window_dialog_input(const DialogWindowCfg *args)
{
    EMBED_CALL(input_event.handle, InputEventCfg, .handlers = &s_dialog_handlers, .window = EMBED_NULL,
               .input = args->input);
    // the pointer is on a surface of its own: its move draws nothing on the dialog's frame
    (void)EMBED_CALL(gui_window_pointer_table.surface, GuiWindowPointerCfg, .pointer = &s_dialog_window.pointer,
                     .input = args->input,
                     .hit = EMBED_CALL(gui_window_dialog_table.hit, DialogWindowCfg, .input = args->input));
}
