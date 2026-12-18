// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dialog.h: a modal dialog in a system window of its own, owned by the window that asks it. It lies on the glass
// as Preferences does. A head band holds the title and the close mark, and the body holds lines of text. A foot row
// holds the buttons at its right. A press, Enter or Escape gives the answer as a change (dialog.c)
#ifndef WINDOW_DIALOG_H
#define WINDOW_DIALOG_H
#include "../glass/glass.h"
#include "embed_dispatch_layout.h"
#include "frame.h"
#include "glyphs.h"
#include "palette.h"

typedef struct DialogCfg DialogCfg;
typedef struct DialogAskCfg DialogAskCfg;
typedef struct DialogWantCfg DialogWantCfg;
typedef struct DialogWidthCfg DialogWidthCfg;
typedef struct DialogReadCfg DialogReadCfg;
typedef struct DialogKeyCfg DialogKeyCfg;
typedef struct DialogPointCfg DialogPointCfg;
typedef struct DialogDrawCfg DialogDrawCfg;

// The max buttons, and the max bytes of the title, of the body and of a button's label, with the end byte
#define DIALOG_BUTTONS_MAX 4u
#define DIALOG_TITLE 128u
#define DIALOG_BODY 1024u
#define DIALOG_LABEL 32u
// The sizes in unscaled pixels, where the mat is the band of glass between the border of the window and the sheet. The
// pad is the inset of the sheet to its text and buttons. Then the height of the head band, of a body line and of a
// button. Then the padding each side of a label, the least width of a button and the space between two buttons.
// Last, the width of the close mark and the side of its cross, and the rounding of a button and of the window. Then
// the text size and the least width
#define DIALOG_MAT 6
#define DIALOG_PAD 12
#define DIALOG_HEAD 36
#define DIALOG_LINE 22
#define DIALOG_BUTTON_HEIGHT 28
#define DIALOG_BUTTON_PAD 16
#define DIALOG_BUTTON_MIN 88
#define DIALOG_BUTTON_SPACE 8
#define DIALOG_CLOSE_WIDTH 32
#define DIALOG_CLOSE_SIDE 10
#define DIALOG_BUTTON_RADIUS 6u
#define DIALOG_WINDOW_RADIUS 8u
#define DIALOG_SIZE 13u
#define DIALOG_MIN_WIDTH 420

// What an input does to the dialog: nothing, or a change that needs a new frame. Else the answer of a button in
// `button`, or the dialog closed with no answer
#define DIALOG_NOTHING 0u
#define DIALOG_DRAWN 1u
#define DIALOG_ANSWERED 2u
#define DIALOG_CLOSED 3u
typedef struct
{
    unsigned int type;
    unsigned int button;
} DialogChange;

// The dialog: whether it shows and holds the focus, its client's size and scale, its texts, and each button's width
// at the scale. `preferred` is the button Enter presses. `marked` is the button with the keys. `pointed` is the button
// under the pointer and `pressed` the button a press went down on, each DIALOG_BUTTONS_MAX for none
typedef struct
{
    int displayed;
    int focused;
    unsigned int width;
    unsigned int height;
    int scale;
    char title[DIALOG_TITLE];
    char body[DIALOG_BODY];
    char label[DIALOG_BUTTONS_MAX][DIALOG_LABEL];
    int button_width[DIALOG_BUTTONS_MAX];
    unsigned int buttons;
    unsigned int preferred;
    unsigned int marked;
    unsigned int pointed;
    unsigned int pressed;
    int close_pointed;
    int close_pressed;
    int error;
} Dialog;

// a dialog not displayed
void dialog_init(const DialogCfg *args);
// The dialog displayed with `title`, the lines of `body` and the `count` labels of `labels`, `preferred` the button
// Enter presses. Where `error` is not zero, the dialog tells of an error and its focus border is in the error color. It
// returns 1, or 0 where the count is 0 or more than DIALOG_BUTTONS_MAX, and then nothing changes
int dialog_ask(const DialogAskCfg *args);
// the client's size at `scale` that shows the title, every line and every button
void dialog_want(const DialogWantCfg *args);
// the client sized `width` by `height` at `scale`, each button's width measured with `glyphs`
void dialog_resize(const DialogWidthCfg *args);
// Where each part is in the client: the head band, the close mark, the body and the button `at`
Rect dialog_head_rect(const DialogReadCfg *args);
Rect dialog_close_rect(const DialogReadCfg *args);
Rect dialog_body_rect(const DialogReadCfg *args);
Rect dialog_button_rect(const DialogReadCfg *args);
// A key named `name`. Enter answers the button with the keys, and Escape closes. Tab and Right move the keys to the
// next button, and Shift+Tab and Left to the one before
void dialog_key(const DialogKeyCfg *args);
// The pointer at x, y: moved, pressed down or let up. A release on the button or the close mark that the press went
// down on answers it
void dialog_move(const DialogPointCfg *args);
void dialog_press(const DialogPointCfg *args);
void dialog_release(const DialogPointCfg *args);
// the dialog drawn into `raster` over its lattice `ground`, or over the deep color where `ground` is NULL
void dialog_draw(const DialogDrawCfg *args);
struct DialogCfg
{
    Dialog *dialog;
};

struct DialogAskCfg
{
    Dialog *dialog;
    const char *title;
    const char *body;
    const char *const *labels;
    unsigned int count;
    unsigned int preferred;
    int error;
};

struct DialogWantCfg
{
    const Dialog *dialog_read;
    Glyphs *glyphs;
    int scale;
    unsigned int *width_pointer;
    unsigned int *height_pointer;
};

struct DialogWidthCfg
{
    Dialog *dialog;
    Glyphs *glyphs;
    unsigned int width;
    unsigned int height;
    int scale;
};

struct DialogReadCfg
{
    const Dialog *dialog_read;
    unsigned int at;
};

struct DialogKeyCfg
{
    Dialog *dialog;
    const char *name;
    DialogChange *change;
};

struct DialogPointCfg
{
    Dialog *dialog;
    int x;
    int y;
    DialogChange *change;
};

struct DialogDrawCfg
{
    const Dialog *dialog_read;
    Raster *raster;
    Glyphs *glyphs;
    const Palette *palette;
    const Raster *ground;
};

typedef struct
{
    void (*init)(const DialogCfg *args);
} DialogNs;
EMBED_TABLE_LAYOUT(DialogNs, init);
EMBED_TABLE_STORAGE DialogNs window_dialog EMBED_UNUSED = {
    .init = dialog_init,
};

typedef struct
{
    int (*ask)(const DialogAskCfg *args);
} DialogAskNs;
EMBED_TABLE_LAYOUT(DialogAskNs, ask);
EMBED_TABLE_STORAGE DialogAskNs dialog_asking EMBED_UNUSED = {
    .ask = dialog_ask,
};

typedef struct
{
    void (*want)(const DialogWantCfg *args);
} DialogWantNs;
EMBED_TABLE_LAYOUT(DialogWantNs, want);
EMBED_TABLE_STORAGE DialogWantNs dialog_wanting EMBED_UNUSED = {
    .want = dialog_want,
};

typedef struct
{
    void (*resize)(const DialogWidthCfg *args);
} DialogWidthNs;
EMBED_TABLE_LAYOUT(DialogWidthNs, resize);
EMBED_TABLE_STORAGE DialogWidthNs dialog_width EMBED_UNUSED = {
    .resize = dialog_resize,
};

typedef struct
{
    Rect (*head_rect)(const DialogReadCfg *args);
    Rect (*close_rect)(const DialogReadCfg *args);
    Rect (*body_rect)(const DialogReadCfg *args);
    Rect (*button_rect)(const DialogReadCfg *args);
} DialogReadNs;
EMBED_TABLE_LAYOUT(DialogReadNs, head_rect, close_rect, body_rect, button_rect);
EMBED_TABLE_STORAGE DialogReadNs window_dialog_read EMBED_UNUSED = {
    .head_rect = dialog_head_rect,
    .close_rect = dialog_close_rect,
    .body_rect = dialog_body_rect,
    .button_rect = dialog_button_rect,
};

typedef struct
{
    void (*key)(const DialogKeyCfg *args);
} DialogKeyNs;
EMBED_TABLE_LAYOUT(DialogKeyNs, key);
EMBED_TABLE_STORAGE DialogKeyNs dialog_keys EMBED_UNUSED = {
    .key = dialog_key,
};

typedef struct
{
    void (*move)(const DialogPointCfg *args);
    void (*press)(const DialogPointCfg *args);
    void (*release)(const DialogPointCfg *args);
} DialogPointNs;
EMBED_TABLE_LAYOUT(DialogPointNs, move, press, release);
EMBED_TABLE_STORAGE DialogPointNs dialog_point EMBED_UNUSED = {
    .move = dialog_move,
    .press = dialog_press,
    .release = dialog_release,
};

typedef struct
{
    void (*draw)(const DialogDrawCfg *args);
} DialogDrawNs;
EMBED_TABLE_LAYOUT(DialogDrawNs, draw);
EMBED_TABLE_STORAGE DialogDrawNs dialog_drawing EMBED_UNUSED = {
    .draw = dialog_draw,
};

#endif
