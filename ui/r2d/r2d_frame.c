// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_frame.c: the frames of r2d, on the thread of the window. The menus take an input first (r2d_menus.c), and then
// the chrome (r2d_chrome.c). An input that the chrome does not take goes to the skeleton view as the floated view of
// tab routes it (ui/gui/src/window_floated_view.c). A key that the view passes runs its command of the catalog of r2d.
//
// Each frame runs the commands of the door, and asks the baker for the sheet where the text or the art changed. The
// baker bakes on a thread of its own, and the editor shows the last sheet until the new one is there. Then the frame
// steps the editor and ticks the chrome. Where the window owes a frame, it draws the base, the view, and the chrome's
// parts over them, in the order of tab (ui/gui/src/window_step.c). Then the window of Preferences follows
// (r2d_preferences.c). Last it tells the pacer the next wake
#include "../cli/src/editor/files.h"
#include "r2d.h"
#include "view/gameview_play.h"

// the time and the distance of a double press, those of the main window of tab
#define R2D_DOUBLE_CLICK_MS 500ULL
#define R2D_CLICK_ADJACENT 4

// whether the baker must stop the bake `run`: the window asked for a later one, or r2d ends
static int r2d_bake_stopped(unsigned long long run)
{
    return EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &g_r2d.baked) != run;
}

// the window woken to show the setup pose, which the bake puts before the whole sheet
static void r2d_bake_put(void)
{
    EMBED_CALL(system_table.wake, SystemCfg, .system = g_r2d.system);
}

// The whole text of the view baked into its sheet, inside the call that reads the text. The bake reads the whole
// path, and the editor reads the sheet at that path
static void r2d_text_baked(const EachTextLengthCfg *args)
{
    // Explicit cast reads the context as the count that the baker gave
    const embed_atomic_word_value *const run = (const embed_atomic_word_value *)args->context;
    const R2d *const r2d = &g_r2d;
    EMBED_CALL(r2d_sheets.baked, CliServersSheetsCfg, .root = r2d->root, .path = r2d->path, .text = args->text,
               .size = args->length, .run = *run, .stopped = r2d_bake_stopped, .put = r2d_bake_put);
}

void r2d_baker(void *context)
{
    // Explicit cast reads the context as the state that the start gave
    R2d *const r2d = (R2d *)context;
    embed_atomic_word_value done = 0u;
    for (;;)
    {
        embed_atomic_word_value asked =
            EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->baked);
        if (asked == R2D_BAKER_ENDED)
        {
            return;
        }
        if (asked == done)
        {
            (void)embed_word_wait(
                &(EmbedWordWaitCfg){.word = &r2d->baked, .old_value = asked, .nanoseconds = EMBED_WAIT_INFINITE});
            continue;
        }
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = r2d->view_key, .each = r2d_text_baked,
                         .context = &asked);
        done = asked;
        EMBED_CALL(system_table.wake, SystemCfg, .system = r2d->system);
    }
}

void r2d_art_changed(void)
{
    // the watch has one thread, and so the count has one writer. A count that wraps still changes
    const embed_atomic_word_value count =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &g_r2d.art_changed);
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &g_r2d.art_changed, .value = count + 1u);
    EMBED_CALL(system_table.wake, SystemCfg, .system = g_r2d.system);
}

// The baker asked for the sheet where the serial of the text moved, or a file in the folder of the skeleton changed. A
// text and art as the last bake read them bake no more (servers_sheets_bake.c)
static void r2d_sheet_baked(R2d *r2d)
{
    DocumentMarks marks;
    const embed_atomic_word_value art =
        EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &r2d->art_changed);
    if (!document_marks(r2d->view_key, &marks) || ((marks.serial == r2d->baked_serial) && (art == r2d->art_baked)))
    {
        return;
    }
    r2d->baked_serial = marks.serial;
    r2d->art_baked = art;
    r2d->bakes += 1ULL;
    // Explicit cast takes the count of the bakes as a word, which no run of r2d fills
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &r2d->baked,
               .value = (embed_atomic_word_value)r2d->bakes);
    embed_word_wake(&(EmbedWordWakeCfg){.word = &r2d->baked});
}

// The frame drawn: the base, the view where the large name is not there, and the chrome's parts and the eye over them.
// Then the raster shown with the borders of the window
static void r2d_drawn(R2d *r2d)
{
    r2d->owed = 0;
    if (!r2d->game)
    {
        EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .key = NULL, .shown_out = &r2d->shown);
    }
    EMBED_CALL(r2d_chrome_ground, R2dCfg, .r2d = r2d);
    if (!r2d->chrome.wordmark.exists)
    {
        EMBED_CALL(window_work.draw, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame, .raster = r2d->raster,
                   .glyphs = &r2d->glyphs, .icons = &r2d->icons, .palette = r2d->palette);
    }
    EMBED_CALL(r2d_chrome_parts, R2dCfg, .r2d = r2d);
    EMBED_CALL(system_raster.present, SystemRasterCfg, .system = r2d->system, .raster = r2d->raster,
               .border_active = r2d->palette->signal, .border_inactive = r2d->palette->line);
}

// A command of the door run on the window thread, as the strip and the keys run it. The window then owes a frame
static int r2d_door_run(const char *command, const char *const *words, unsigned int count)
{
    const int ran = EMBED_CALL(r2d_command_run, R2dCfg, .r2d = &g_r2d, .text = command, .words = words, .count = count);
    g_r2d.owed = 1;
    return ran;
}

void r2d_framed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    if (r2d->work.open == NULL)
    {
        return;
    }
    (void)reach_take(&(ReachCfg){.run = r2d_door_run});
    r2d_import_ticked(args);
    if (r2d->game)
    {
        // the game editor reads the game again where its texts changed, and bakes no sheet
        r2d->owed =
            EMBED_CALL(r2d_game_editor.step, R2dGameEditorCfg, .key = r2d->view_key, .path = r2d->path) || r2d->owed;
        r2d_scene_begun(args);
    }
    else
    {
        r2d_sheet_baked(r2d);
        EMBED_CALL(r2d_skeleton_editor.shown, R2dSkeletonEditorCfg, .key = r2d->view_key, .root = NULL,
                   .path = r2d->path);
        r2d->owed = EMBED_CALL(r2d_skeleton_editor.step, R2dSkeletonEditorCfg, .key = r2d->view_key,
                               .now_ms = clock_milliseconds()) ||
                    r2d->owed;
    }
    EMBED_CALL(r2d_chrome_ticked, R2dCfg, .r2d = r2d);
    if (r2d->owed && (r2d->frame.width != 0u) && (r2d->raster != NULL) && (r2d->raster->pixels != NULL))
    {
        r2d_drawn(r2d);
    }
    r2d_preferences_framed(args);
    EMBED_CALL(r2d_pace_told, R2dCfg, .r2d = r2d);
}

// The window closed where the view closed. The answer is 1 where it closes
static int r2d_closed(R2d *r2d)
{
    if (EMBED_CALL(window_work.is_open, WorkCfg, .work_read = &r2d->work))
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

void r2d_right_pressed(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    const unsigned int index = EMBED_CALL(window_work.hit, WorkCfg, .work_read = &r2d->work, .frame = &r2d->frame,
                                          .glyphs = &r2d->glyphs, .x = input->x, .y = input->y);
    const unsigned int answer =
        EMBED_CALL(window_work.right_press, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                   .index = index, .x = input->x, .y = input->y, .mods = input->mods, .clicks = 1u);
    r2d->held = (answer != WORK_PASSED) ? R2D_HELD_RIGHT : R2D_HELD_NONE;
    if (answer == WORK_PASSED)
    {
        r2d_menus_popped(args);
    }
}

// A press of the right or the middle button, where the view takes it, holds the view until the release of it. A press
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
        EMBED_CALL(r2d_right_pressed, R2dCfg, .r2d = r2d, .input = input);
        return;
    }
    if (input->button == BUTTON_MIDDLE)
    {
        const unsigned int answer = EMBED_CALL(window_work.middle_press, WorkCfg, .work = &r2d->work,
                                               .frame = &r2d->frame, .glyphs = &r2d->glyphs, .index = index,
                                               .x = input->x, .y = input->y, .mods = input->mods, .clicks = 1u);
        r2d->held = (answer != WORK_PASSED) ? R2D_HELD_MIDDLE : R2D_HELD_NONE;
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

void r2d_released(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    const Input *const input = args->input;
    const unsigned int other = (input->button == BUTTON_RIGHT) ? R2D_HELD_RIGHT : R2D_HELD_MIDDLE;
    const unsigned int held = (input->button == BUTTON_LEFT) ? R2D_HELD_LEFT : other;
    if (r2d->held != held)
    {
        return;
    }
    EMBED_CALL(window_work.released, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
               .x = input->x, .y = input->y);
    r2d_preferences_panels_saved();
    r2d_preferences_play_saved();
    r2d->held = R2D_HELD_NONE;
    if (input->button == BUTTON_RIGHT)
    {
        r2d_menus_popped(args);
    }
}

// A key that the view passes runs the command of its item in the catalog of r2d, as the keys of tab do
// (window_step.c)
static void r2d_key_passed(R2d *r2d, const char *name)
{
    CommandLineItem item;
    if (menus_keyed(&(MenusCfg){.name = name, .item = &item}))
    {
        (void)EMBED_CALL(r2d_command_run, R2dCfg, .r2d = r2d, .text = item.command, .asking = 1);
    }
}

void r2d_pointer_sent(const R2dCfg *args)
{
    R2d *const r2d = args->r2d;
    // the pointer is over one window at a time: Preferences while its own shows, and else the main window
    const int preferring = (r2d->preferences_system != NULL) && r2d->preferences_view.pointer.shown;
    Pointer *const pointer = preferring ? &r2d->preferences_view.pointer : &r2d->pointer;
    System *const system = preferring ? r2d->preferences_system : r2d->system;
    const int scale = preferring ? r2d->preferences_view.preferences.scale : r2d->frame.scale;
    const Rect part = EMBED_CALL(window_pointer_read.rect, PointerReadCfg, .pointer_read = pointer, .scale = scale);
    const int shown = pointer->shown && (part.width > 0) && (part.height > 0);
    if (!shown)
    {
        if (r2d->pointer_shown_sent)
        {
            EMBED_CALL(window_system_pointer.put, SystemPointerCfg, .at = 0u, .system_read = system, .shown = 0);
            r2d->pointer_shown_sent = 0;
        }
        return;
    }
    // The picture bakes the sheet where the scale or a pointer color changed. Then the count of bakes tells a new
    // picture from the one on the surface
    const Color *const picture = EMBED_CALL(pointer_raster.picture, PointerRasterCfg, .pointer = pointer,
                                            .palette = r2d->palette, .scale = scale);
    const int pictured = (r2d->pointer_sent == pointer) && (r2d->pointer_shape_sent == pointer->shape) &&
                         (r2d->pointer_bakes_sent == pointer->sheet.bakes) && (r2d->pointer_scale_sent == scale);
    // a picture's sides are a few dozen pixels, not negative
    EMBED_CALL(window_system_pointer.put, SystemPointerCfg, .at = 0u, .system_read = system,
               .picture = pictured ? NULL : picture, .width = (unsigned int)part.width,
               .height = (unsigned int)part.height, .x = part.x, .y = part.y, .shown = 1);
    r2d->pointer_sent = pointer;
    r2d->pointer_shape_sent = pointer->shape;
    r2d->pointer_bakes_sent = pointer->sheet.bakes;
    r2d->pointer_scale_sent = scale;
    r2d->pointer_shown_sent = 1;
}

// An input of the window: to the chrome, then to the skeleton view where the chrome does not take it. Then the frame
// drawn again. A move goes to the chrome and to the view that holds the pointer. A press or a key takes the tip away
static void r2d_input(const EachInputCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    const Input *const input = args->input;
    // the system can give the focus while it makes the window, before r2d has the window and its view
    if (r2d->system == NULL)
    {
        return;
    }
    r2d->owed = 1;
    // the pointer follows each move, press, release and wheel, and goes off the window as the pointer leaves
    if ((input->type == INPUT_MOVED) || (input->type == INPUT_DOWN) || (input->type == INPUT_UP) ||
        (input->type == INPUT_WHEEL) || (input->type == INPUT_LEFT))
    {
        (void)EMBED_CALL(r2d_chrome_pointed, R2dCfg, .r2d = r2d, .input = (input->type == INPUT_LEFT) ? NULL : input);
        EMBED_CALL(r2d_pointer_sent, R2dCfg, .r2d = r2d);
    }
    // a press or a key takes the tip away, as in tab (ui/gui/src/window_input.c)
    if ((input->type == INPUT_DOWN) || (input->type == INPUT_KEY))
    {
        EMBED_CALL(r2d_chrome_tip_cleared, R2dCfg, .r2d = r2d);
    }
    if (input->type == INPUT_DOWN)
    {
        const int taken =
            (r2d->held == R2D_HELD_NONE) && (EMBED_CALL(r2d_menus_pressed, R2dCfg, .r2d = r2d, .input = input) ||
                                             EMBED_CALL(r2d_chrome_pressed, R2dCfg, .r2d = r2d, .input = input));
        if (!taken)
        {
            r2d_pressed(r2d, input);
        }
    }
    else if (input->type == INPUT_UP)
    {
        EMBED_CALL(r2d_chrome_released, R2dCfg, .r2d = r2d, .input = input);
        EMBED_CALL(r2d_released, R2dCfg, .r2d = r2d, .input = input);
    }
    else if (input->type == INPUT_MOVED)
    {
        EMBED_CALL(r2d_chrome_moved, R2dCfg, .r2d = r2d, .input = input);
        if (r2d->held != R2D_HELD_NONE)
        {
            (void)EMBED_CALL(window_work.moved, WorkCfg, .work = &r2d->work, .frame = &r2d->frame,
                             .glyphs = &r2d->glyphs, .x = input->x, .y = input->y, .mods = input->mods);
        }
        else
        {
            EMBED_CALL(r2d_menus_moved, R2dCfg, .r2d = r2d, .input = input);
            EMBED_CALL(window_work.pointed, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                       .x = input->x, .y = input->y, .mods = input->mods);
        }
    }
    else if (input->type == INPUT_LEFT)
    {
        EMBED_CALL(r2d_chrome_moved, R2dCfg, .r2d = r2d, .input = NULL);
        // a place off the window is on no part of the view
        EMBED_CALL(window_work.pointed, WorkCfg, .work = &r2d->work, .frame = &r2d->frame, .glyphs = &r2d->glyphs,
                   .x = -1, .y = -1);
    }
    else if (input->type == INPUT_WHEEL)
    {
        if (!EMBED_CALL(r2d_menus_wheeled, R2dCfg, .r2d = r2d, .input = input))
        {
            (void)EMBED_CALL(window_work.wheel, WorkCfg, .work = &r2d->work, .frame = &r2d->frame,
                             .glyphs = &r2d->glyphs, .x = input->x, .y = input->y, .rows = input->rows,
                             .mods = input->mods);
        }
    }
    else if (input->type == INPUT_KEY)
    {
        const int answer = EMBED_CALL(r2d_menus_keyed, R2dCfg, .r2d = r2d, .text = input->name) ||
                           EMBED_CALL(window_work.key, WorkCfg, .work = &r2d->work, .frame = &r2d->frame,
                                      .glyphs = &r2d->glyphs, .name = input->name);
        if (answer == 0)
        {
            r2d_key_passed(r2d, input->name);
        }
    }
    else if (input->type == INPUT_TEXT)
    {
        // the text of a key that an open menu takes is not a text of the view
        if (menus_levels() == 0u)
        {
            (void)EMBED_CALL(window_work.text, WorkCfg, .work = &r2d->work, .frame = &r2d->frame,
                             .glyphs = &r2d->glyphs, .text = input->text, .length = input->size);
        }
    }
    else if (input->type == INPUT_FOCUS)
    {
        // the focus is on the main window, and not on Preferences
        r2d->preferences_view.preferences.focused = 0;
        // another program can change the files, and so the Project lists its folders again, as the Unity editor does
        cli_files_explorer_refresh();
        r2d->preferences_view.pending = 1;
    }
    else if (!r2d->game || (menus_levels() != 0u) || !EMBED_CALL(gameview_play.given, GameviewPlayCfg, .input = input))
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

// The client sized: the rasters, the chrome and the frame take the size, in the order of tab (ui/gui/src/window.c). A
// size that they do not take keeps the size that the window has. Then the frame drawn
static void r2d_sized(const EachWidthHeightScaleCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    (void)EMBED_CALL(r2d_chrome_sized, R2dCfg, .r2d = r2d, .width = args->width, .height = args->height,
                     .scale = args->scale);
    // a new scale bakes the pointer again at that scale
    EMBED_CALL(r2d_pointer_sent, R2dCfg, .r2d = r2d);
    EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
}

// the system asks the window to close: r2d ends
static void r2d_closing(void *context)
{
    R2d *const r2d = (R2d *)context;
    EMBED_CALL(system_table.close, SystemCfg, .system = r2d->system);
}

// The place of the pointer on the window: the sizes, the controls, the caption and the client, as the chrome lays them.
// The system asks on the thread of the window
static unsigned int r2d_hit(const EachInputCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    return EMBED_CALL(r2d_chrome_hit, R2dCfg, .r2d = (R2d *)args->context, .input = args->input);
}

// the window gone off the screen or back on it: the lattice's clock stands still while it is off
static void r2d_displayed(const CallbackCfgEachDisplayedCfg *args)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)args->context;
    EMBED_CALL(gui_chrome.shown, GuiChromeCfg, .chrome = &r2d->chrome, .on = args->displayed,
               .time_ms = clock_milliseconds());
    r2d->owed = 1;
    EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
}

// a change of the system's wish for less motion: the claim, the eye and the lattice take it
static void r2d_motion(void *context)
{
    // Explicit cast reads the context as the state that the open gave
    R2d *const r2d = (R2d *)context;
    r2d->chrome.motion_system =
        EMBED_CALL(window_system_position.motion_reduce, SystemPositionCfg, .system_read = r2d->system);
    EMBED_CALL(gui_chrome.motion, GuiChromeCfg, .chrome = &r2d->chrome, .frame = &r2d->frame, .palette = r2d->palette,
               .menubar = &r2d->menubar, .glyphs = &r2d->glyphs, .time_ms = clock_milliseconds());
    r2d->owed = 1;
    EMBED_CALL(r2d_framed, R2dCfg, .r2d = r2d);
}

const SystemEvents g_r2d_events = {
    .sized = r2d_sized,
    .input = r2d_input,
    .woken = r2d_woken,
    .closing = r2d_closing,
    .hit = r2d_hit,
    .displayed = r2d_displayed,
    .motion = r2d_motion,
};
