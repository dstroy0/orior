// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_text.h: the text of the file that r2d has open, by the key of its view. Each read and each write of that text
// goes through these calls. The lines count from 0 (r2d_text.c)
#ifndef R2D_TEXT_H
#define R2D_TEXT_H
#include "../../includes/develop/editor/view.h"

typedef struct R2dTextCfg R2dTextCfg;

// The count of the lines of a text, and its serial. Each change gives the text a serial that no text had before
typedef struct
{
    unsigned long long lines;
    unsigned long long serial;
} R2dTextMarks;

// The text of the file at `path` from the top of the tree `root` opened, and its key into `key_out`, sized for
// NAME_MAX_LEN bytes. A text that is open stays as it is. 1, or 0 with the reason onto `err_msg`
int r2d_text_opened(const R2dTextCfg *args);
// the text `key` closed, with its changes and its steps gone
void r2d_text_closed(const R2dTextCfg *args);
// the marks of the text `key` into `marks`: 1, or 0 where there is no such text
int r2d_text_marks(const char *key, R2dTextMarks *marks);
// The lines from `first` to `last` of the text `key` onto `out`, with a line end after each one but the last. 1, or 0
// where there is no such text or `out` is full
int r2d_text_read(const R2dTextCfg *args);
// the same lines given to `each` with `context`, for its call alone
int r2d_text_spanned(const R2dTextCfg *args);
// each line of the text `key` given to `each` with `context`, for its call alone
int r2d_text_whole(const R2dTextCfg *args);
// The span from `from` to `to` of the text `key` replaced by the `length` bytes at `text`. `drag` is the place of the
// write in its step of undo, one of VIEW_DRAG_*. 1, or 0 where the text does not take the write
int r2d_text_replaced(const R2dTextCfg *args);
// the cursor of the text `key` into `cursor`: 1, or 0 where there is no such text
int r2d_text_cursor(const R2dTextCfg *args);
// the cursor of the text `key` put at `from`: 1, or 0 where there is no such text
int r2d_text_placed(const R2dTextCfg *args);
// The step of undo or of redo that `name` names, `undo` or `redo`. 1, or 0 with the reason onto `err_msg`
int r2d_text_stepped(const R2dTextCfg *args);
// the text `key` written to the file at `path`: 1, or 0 with the reason onto `err_msg`
int r2d_text_saved(const R2dTextCfg *args);
// 1 where the text `key` changed since its last save
int r2d_text_modified(const R2dTextCfg *args);

struct R2dTextCfg
{
    const char *key;
    unsigned long long first;
    unsigned long long last;
    VerbaLinea *out;
    void (*each)(const EachTextLengthCfg *args);
    void *context;
    Position from;
    Position to;
    const char *text;
    unsigned long long length;
    unsigned int drag;
    Position *cursor;
    const char *name;
    const char *root;
    const char *path;
    char *key_out;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*opened)(const R2dTextCfg *args);
    void (*closed)(const R2dTextCfg *args);
    int (*read)(const R2dTextCfg *args);
    int (*spanned)(const R2dTextCfg *args);
    int (*whole)(const R2dTextCfg *args);
    int (*replaced)(const R2dTextCfg *args);
    int (*cursor)(const R2dTextCfg *args);
    int (*placed)(const R2dTextCfg *args);
    int (*stepped)(const R2dTextCfg *args);
    int (*saved)(const R2dTextCfg *args);
    int (*modified)(const R2dTextCfg *args);
} R2dTextNs;
EMBED_TABLE_LAYOUT(R2dTextNs, opened, closed, read, spanned, whole, replaced, cursor, placed, stepped, saved, modified);
EMBED_TABLE_STORAGE R2dTextNs r2d_text EMBED_UNUSED = {
    .opened = r2d_text_opened,
    .closed = r2d_text_closed,
    .read = r2d_text_read,
    .spanned = r2d_text_spanned,
    .whole = r2d_text_whole,
    .replaced = r2d_text_replaced,
    .cursor = r2d_text_cursor,
    .placed = r2d_text_placed,
    .stepped = r2d_text_stepped,
    .saved = r2d_text_saved,
    .modified = r2d_text_modified,
};

#endif
