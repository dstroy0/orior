// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_frame.c: the frames of r2d, on the thread of the window. An input goes to the skeleton view as the floated view
// of tab routes it (ui/gui/src/window_floated_view.c). A key that the view passes can undo or redo, and tab does the
// undo. Each frame applies the whole text that waits and bakes the sheet again where the text changed. Then it steps
// the editor and draws the view over its ground. The pacer wakes the window at each refresh while an animation plays,
// as the pacer of the game compositor does (includes/reddo/reddo2d/game_compositor/game_frame.c)
#include "r2d.h"

// the pause of the pacer where the system has no refresh to wait for
#define R2D_PAUSE_MS 16ULL
// the time and the distance of a double press, those of the main window of tab
#define R2D_DOUBLE_CLICK_MS 500ULL
#define R2D_CLICK_ADJACENT 4

// the pacer: 0 while no animation plays, 1 while one plays, 2 as r2d ends
#define R2D_PACER_STILL 0u
#define R2D_PACER_PLAYING 1u
#define R2D_PACER_ENDED 2u

// The whole text of the view baked into its sheet, inside the call that reads the text. The bake reads the whole
// path, and the editor reads the sheet at that path. The bake writes its diagnostics, and r2d does not show them
static void r2d_text_baked(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the state that the call gave
    R2d *const r2d = (R2d *)args->context;
    char found[ERR_MSG_MAX_LEN];
    VerbaLinea out = mmgr_line_over(found, sizeof(found));
    r2d->bakes += 1ULL;
    EMBED_CALL(cli_servers_sheets.baked, CliServersSheetsCfg, .root = r2d->root, .path = r2d->path, .text = args->text,
               .size = args->length, .run = r2d->bakes, .out = &out);
    (void)mmgr_line_finish(&out);
}

// where the serial of the text of the view moved, the text read whole and its sheet baked again
static void r2d_baked(R2d *r2d)
{
    DocumentMarks marks;
    if (!document_marks(r2d->view_key, &marks) || (marks.serial == r2d->baked_serial))
    {
        return;
    }
    r2d->baked_serial = marks.serial;
    (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = r2d->view_key, .each = r2d_text_baked,
                     .context = r2d);
}

void r2d_framed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    if ((r2d->raster.width == 0u) || (r2d->work.open == NULL))
    {
        return;
    }
    EMBED_CALL(r2d_text_taken, R2dCfg, .r2d = r2d);
    r2d_baked(r2d);
    EMBED_CALL(cli_skeleton_editor.shown, CliSkeletonEditorCfg, .key = r2d->view_key, .root = NULL, .path = r2d->path);
    (void)EMBED_CALL(cli_skeleton_editor.step, CliSkeletonEditorCfg, .key = r2d->view_key,
                     .now_ms = clock_milliseconds());
    // the sides of a raster are far inside an int
    const Rect client = {0, 0, (int)r2d->raster.width, (int)r2d->raster.height};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &r2d->raster, .rect = client,
               .color = r2d->palette->editor_background);
    EMBED_CALL(window_work.draw, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame, .raster = &r2d->raster,
               .glyphs = &r2d->glyphs, .icons = &r2d->icons, .palette = r2d->palette);
    EMBED_CALL(system_raster.present, SystemRasterCfg, .system = r2d->system, .raster = &r2d->raster);
    const unsigned int playing =
        (EMBED_CALL(cli_skeleton_editor.deadline_ms, CliSkeletonEditorCfg, .key = NULL) != 0ULL) ? R2D_PACER_PLAYING
                                                                                                 : R2D_PACER_STILL;
    const embed_atomic_word_value was =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->playing);
    if ((was != R2D_PACER_ENDED) && (was != playing))
    {
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->playing, .value = playing);
        embed_word_wake(&(EmbedWordWakeCfg){.word = &r2d->playing});
    }
}

// The window closed where the link ended or the view closed. The answer is 1 where it closes
static int r2d_closed(R2d *r2d)
{
    const int ended = EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->ended) != 0u;
    if (!ended && EMBED_CALL(window_work.is_open, WorkCfg, .work_read = &r2d->work))
    {
        return 0;
    }
    EMBED_CALL(system_table.close, SystemCfg, .system = r2d->system);
    return 1;
}

// The presses in a row counted at the press `input`. A press within the time of a double press of the last, and near
// its place, counts up. Each other press counts 1. The count copies the one of tab (ui/gui/src/window_internal.h)
static void r2d_clicks_counted(R2d *r2d, const Input *input)
{
    const unsigned long long now_ms = clock_milliseconds();
    const int adjacent =
        ((input->x - r2d->clicked_x) <= R2D_CLICK_ADJACENT) && ((r2d->clicked_x - input->x) <= R2D_CLICK_ADJACENT) &&
        ((input->y - r2d->clicked_y) <= R2D_CLICK_ADJACENT) && ((r2d->clicked_y - input->y) <= R2D_CLICK_ADJACENT);
    r2d->clicks = ((now_ms <= r2d->double_click_deadline_ms) && adjacent) ? (r2d->clicks + 1u) : 1u;
    r2d->double_click_deadline_ms = now_ms + R2D_DOUBLE_CLICK_MS;
    r2d->clicked_x = input->x;
    r2d->clicked_y = input->y;
}

// A press of the right button, where the view takes it, holds the view until the release of the right button. A press
// of the left button on the view holds it until the release. Each move while it holds goes to the view
static void r2d_pressed(R2d *r2d, const Input *input)
{
    if (r2d->held != R2D_HELD_NONE)
    {
        return;
    }
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame,
                                          .glyphs = &r2d->glyphs, .x = input->x, .y = input->y);
    if (input->button == BUTTON_RIGHT)
    {
        const unsigned int answer = EMBED_CALL(window_work.right_press, WorkCfg, .work = &r2d->work,
                                               .frame = &r2d->frame, .glyphs = &r2d->glyphs, .index = index,
                                               .x = input->x, .y = input->y, .mods = input->mods, .clicks = 1u);
        r2d->held = (answer != WORK_PASSED) ? R2D_HELD_RIGHT : R2D_HELD_NONE;
        return;
    }
    if ((input->button != BUTTON_LEFT) || (index == WORK_OUTSIDE))
    {
        return;
    }
    r2d_clicks_counted(r2d, input);
    (void)EMBED_CALL(window_work.press, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                     .index = index, .x = input->x, .y = input->y, .mods = input->mods, .clicks = r2d->clicks);
    r2d->held = R2D_HELD_LEFT;
}

// the release of the button that holds the view ends the hold, and the release of another button does nothing
static void r2d_released(R2d *r2d, const Input *input)
{
    const unsigned int held = (input->button == BUTTON_RIGHT) ? R2D_HELD_RIGHT : R2D_HELD_LEFT;
    if (r2d->held != held)
    {
        return;
    }
    EMBED_CALL(window_work.released, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
               .x = input->x, .y = input->y);
    r2d->held = R2D_HELD_NONE;
}

// A key that the view passes. Ctrl+Z asks tab to undo, and Ctrl+Y and Ctrl+Shift+Z ask it to redo. The system names
// Ctrl as Mod in the name of a key. Tab keeps the undo of the text, and its whole text comes back after it
static void r2d_key_passed(R2d *r2d, const char *name)
{
    const int undo = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = "Mod+Z", .cap = NAME_MAX_LEN);
    const int redo = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = "Mod+Y", .cap = NAME_MAX_LEN) ||
                     EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = "Mod+Shift+Z", .cap = NAME_MAX_LEN);
    if (undo || redo)
    {
        EMBED_CALL(r2d_link_sent, R2dCfg, .r2d = r2d, .mark = undo ? R2D_MARK_UNDO : R2D_MARK_REDO);
    }
}

// an input of the window: to the skeleton view, then the frame drawn again
static void r2d_input(const EachInputCfg *args)
{
    R2d *const r2d = (R2d *)args->context;
    const Input *const input = args->input;
    if (input->type == INPUT_DOWN)
    {
        r2d_pressed(r2d, input);
    }
    else if (input->type == INPUT_UP)
    {
        r2d_released(r2d, input);
    }
    else if ((input->type == INPUT_MOVED) && (r2d->held != R2D_HELD_NONE))
    {
        (void)EMBED_CALL(window_work.moved, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                         .x = input->x, .y = input->y, .mods = input->mods);
    }
    else if (input->type == INPUT_WHEEL)
    {
        (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                         .x = input->x, .y = input->y, .rows = input->rows);
    }
    else if (input->type == INPUT_KEY)
    {
        const int answer = EMBED_CALL(window_work.key, WorkCfg, .work = &r2d->work, .frame = &r2d->frame,
                                      .glyphs = &r2d->glyphs, .name = input->name);
        if (answer == 0)
        {
            r2d_key_passed(r2d, input->name);
        }
    }
    else if (input->type == INPUT_TEXT)
    {
        (void)EMBED_CALL(window_work.text, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                         .text = input->text, .length = input->size);
    }
    else
    {
        return;
    }
    if (!r2d_closed(r2d))
    {
        EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
    }
}

// a wake from the reader or the pacer: the window closes where the link ended, else r2d draws the frame
static void r2d_woken(void *context)
{
    R2d *const r2d = (R2d *)context;
    if (!r2d_closed(r2d))
    {
        EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
    }
}

// The client sized: the raster takes the size within the monitor. The frame is the whole client at the scale that the
// system draws at. The frame copies the floated frame of tab (ui/gui/src/window_floated.c)
static void r2d_sized(const EachWidthHeightScaleCfg *args)
{
    R2d *const r2d = (R2d *)args->context;
    const int fits = (args->width <= r2d->monitor_width) && (args->height <= r2d->monitor_height);
    r2d->raster.width = fits ? args->width : 0u;
    r2d->raster.height = fits ? args->height : 0u;
    WindowFrame *const frame = &r2d->frame;
    memor.set(&(MemoriaCfg){.dst = frame, .val = 0, .bytes = sizeof(*frame)});
    frame->width = r2d->raster.width;
    frame->height = r2d->raster.height;
    frame->scale = (args->scale > 0) ? args->scale : SCALE_ONE;
    // the sides of a client are far inside an int
    const Rect client = {0, 0, (int)r2d->raster.width, (int)r2d->raster.height};
    frame->inside = client;
    frame->editor = client;
    EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
}

// the system asks the window to close: r2d ends
static void r2d_closing(void *context)
{
    R2d *const r2d = (R2d *)context;
    EMBED_CALL(system_table.close, SystemCfg, .system = r2d->system);
}

// the whole client takes the input of the view, and none of it moves or sizes the window
static unsigned int r2d_hit(const EachInputCfg *args)
{
    (void)args;
    return HIT_CLIENT;
}

const SystemEvents g_r2d_events = {
    .sized = r2d_sized,
    .input = r2d_input,
    .woken = r2d_woken,
    .closing = r2d_closing,
    .hit = r2d_hit,
};

void r2d_paced(void *context)
{
    R2d *const r2d = (R2d *)context;
    for (;;)
    {
        const embed_atomic_word_value playing =
            EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->playing);
        if (playing == R2D_PACER_ENDED)
        {
            return;
        }
        if (playing == R2D_PACER_STILL)
        {
            (void)embed_word_wait(
                &(EmbedWordWaitCfg){.word = &r2d->playing, .old_value = playing, .nanoseconds = EMBED_WAIT_INFINITE});
            continue;
        }
        if (system_refresh_wait() == 0)
        {
            platform_paused(R2D_PAUSE_MS);
        }
        EMBED_CALL(system_table.wake, SystemCfg, .system = r2d->system);
    }
}
