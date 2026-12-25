// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dialog_window.h: the dialog's system window on the view's thread. dialog_window.c holds the dialog, its raster and
// its lattice, the pointer on it, and the answer. It passes each input to the dialog part (includes/window/dialog.c).
// It sends the answer to the kept command of the interface, or keeps it for the caller. The view opens the window
// modal over its owner while the dialog shows, and closes it after (thread.c)
#ifndef GUI_DIALOG_WINDOW_H
#define GUI_DIALOG_WINDOW_H
#include "../../../includes/graphics/raster/raster.h"
#include "../../../includes/window/dialog.h"
#include "../../../includes/window/ground.h"
#include "../../../includes/window/input_event.h"
#include "../../../includes/window/palette.h"
#include "../../../includes/window/pointer.h"
#include "../../../includes/window/window_thread/window_thread_calls.h"
#include "embed_dispatch_layout.h"

typedef struct GuiWindowDialogAskCfg GuiWindowDialogAskCfg;
typedef struct GuiWindowDialogWantCfg GuiWindowDialogWantCfg;
typedef struct DialogWindowCfg DialogWindowCfg;

// The dialog's window holds the dialog, its raster and the capacity of the raster's pages in pixels. Then its lattice
// and the two rasters of the lattice, whether the window owes a frame, and the system's scale. Then the surface that
// owns the dialog, whether a command waits on the answer, the answer, and the pointer on the window
typedef struct
{
    Dialog dialog;
    Raster raster;
    unsigned long long capacity;
    Background ground;
    Raster ground_raster;
    Raster ground_next;
    int pending;
    int system_scale;
    unsigned int owner;
    int held;
    DialogChange answer;
    Pointer pointer;
} DialogWindow;

// The dialog's lattice, still until the window shows, the pointer and the dialog made empty. 1, or 0 where the
// lattice has no slot left
int dialog_window_init(const DialogWindowCfg *args);
// The lattice and the rasters let go. The pages go back with the window's block
void dialog_window_free(const DialogWindowCfg *args);
// The dialog asked over the surface `owner`: 1, or 0 where a dialog shows already or the owner is not a surface of
// the view. `held` tells that a command waits on the answer
int gui_window_dialog_ask(const GuiWindowDialogAskCfg *args);
// the size the dialog's client wants at the main window's scale
void gui_window_dialog_want(const GuiWindowDialogWantCfg *args);
// The dialog's client set to `width` by `height` at the system's scale. The raster takes its pages on the first call,
// with room for the largest monitor. Then the input passed to the dialog, what a pixel is on, written into `hits`, and
// the frame drawn into the raster. Last, the dialog closed by the system's close
void gui_window_dialog_resize(const DialogWindowCfg *args);
void gui_window_dialog_input(const DialogWindowCfg *args);
unsigned int gui_window_dialog_hit(const DialogWindowCfg *args);
void gui_window_dialog_hits(const DialogWindowCfg *args);
void gui_window_dialog_draw(const DialogWindowCfg *args);
void gui_window_dialog_close(const DialogWindowCfg *args);
// While the dialog shows, the lattice steps, and a step that changes it owes a frame
void dialog_window_tick(const DialogWindowCfg *args);
// The time in ms of the lattice's next step while the dialog shows, else 0
unsigned long long dialog_window_deadline_ms(const DialogWindowCfg *args);
// A frame owed where the lattice shows a change
void dialog_window_shown(const DialogWindowCfg *args);
// A frame owed, as where the view did not take the last one
void dialog_window_owed(const DialogWindowCfg *args);
// The answer, given back once: the call then keeps none
DialogChange dialog_window_answer_take(const DialogWindowCfg *args);
// The dialog's window, to read
const DialogWindow *dialog_window_read(const DialogWindowCfg *args);
// The pointer on the dialog's window. The view's thread bakes its picture through it
Pointer *dialog_window_pointer(const DialogWindowCfg *args);

struct GuiWindowDialogAskCfg
{
    unsigned int owner;
    const char *title;
    const char *body;
    const char *const *labels;
    unsigned int count;
    unsigned int preferred;
    int held;
    int error;
};

struct GuiWindowDialogWantCfg
{
    int scale;
    unsigned int *width_pointer;
    unsigned int *height_pointer;
};

struct DialogWindowCfg
{
    const Palette *palette;
    unsigned int width;
    unsigned int height;
    int system_scale;
    unsigned int display_width;
    unsigned int display_height;
    ViewHits *hits;
    const Input *input;
};

typedef struct
{
    int (*init)(const DialogWindowCfg *args);
    void (*free)(const DialogWindowCfg *args);
    void (*tick)(const DialogWindowCfg *args);
    unsigned long long (*deadline_ms)(const DialogWindowCfg *args);
    void (*shown)(const DialogWindowCfg *args);
    void (*owed)(const DialogWindowCfg *args);
    DialogChange (*answer_take)(const DialogWindowCfg *args);
    const DialogWindow *(*read)(const DialogWindowCfg *args);
    Pointer *(*pointer)(const DialogWindowCfg *args);
} DialogWindowNs;
EMBED_TABLE_LAYOUT(DialogWindowNs, init, free, tick, deadline_ms, shown, owed, answer_take, read, pointer);
EMBED_TABLE_STORAGE DialogWindowNs gui_dialog_window EMBED_UNUSED = {
    .init = dialog_window_init,
    .free = dialog_window_free,
    .tick = dialog_window_tick,
    .deadline_ms = dialog_window_deadline_ms,
    .shown = dialog_window_shown,
    .owed = dialog_window_owed,
    .answer_take = dialog_window_answer_take,
    .read = dialog_window_read,
    .pointer = dialog_window_pointer,
};

typedef struct
{
    int (*ask)(const GuiWindowDialogAskCfg *args);
} GuiWindowDialogAskNs;
EMBED_TABLE_LAYOUT(GuiWindowDialogAskNs, ask);
EMBED_TABLE_STORAGE GuiWindowDialogAskNs gui_window_dialog_asking EMBED_UNUSED = {
    .ask = gui_window_dialog_ask,
};

typedef struct
{
    void (*want)(const GuiWindowDialogWantCfg *args);
    void (*resize)(const DialogWindowCfg *args);
    void (*input)(const DialogWindowCfg *args);
    unsigned int (*hit)(const DialogWindowCfg *args);
    void (*hits)(const DialogWindowCfg *args);
    void (*draw)(const DialogWindowCfg *args);
    void (*close)(const DialogWindowCfg *args);
} GuiWindowDialogNs;
EMBED_TABLE_LAYOUT(GuiWindowDialogNs, want, resize, input, hit, hits, draw, close);
EMBED_TABLE_STORAGE GuiWindowDialogNs gui_window_dialog_table EMBED_UNUSED = {
    .want = gui_window_dialog_want,
    .resize = gui_window_dialog_resize,
    .input = gui_window_dialog_input,
    .hit = gui_window_dialog_hit,
    .hits = gui_window_dialog_hits,
    .draw = gui_window_dialog_draw,
    .close = gui_window_dialog_close,
};

#endif
