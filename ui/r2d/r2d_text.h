// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// r2d_text.h: the text of the file that r2d has open, by the key of its view. Each read and each write of that text
// goes through these calls. The lines count from 0, and the columns are UTF-16 units (r2d_text.c)
#ifndef R2D_TEXT_H
#define R2D_TEXT_H
#include "../../includes/develop/editor/document.h"
#include "../../includes/develop/file_paging/file_paging.h"

// the head of the key of a text, before the path of its file from the top of the tree
#define R2D_TEXT_KEY_HEAD "window:"

// the part that the name of each file has that a text puts beside its own
#define R2D_TEXT_BESIDE ".r2d~"

// The place of a write in its step of undo. It is a step of its own, the first write of a step, or a later write of
// that step. One undo takes back a whole step, as that of a drag
#define R2D_TEXT_ALONE 0u
#define R2D_TEXT_BEGUN 1u
#define R2D_TEXT_JOINED 2u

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
// Each text with no edit read again from its file, where another program changed that file. 1 where a text did
int r2d_text_refreshed(void);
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
// write in its step of undo, R2D_TEXT_*. 1, or 0 where the text does not take the write
int r2d_text_replaced(const R2dTextCfg *args);
// The `count` edits at `edits_read` of whole lines put into the text `key` as one step of undo at the place `drag`. The
// lines of each edit are those of the text before the call, and no edit starts before the end of the one before it. 1,
// or 0 where the text does not take them
int r2d_text_lined(const R2dTextCfg *args);
// the place in a text after the `length` bytes at `text`, which start at `from`
Position r2d_text_end(const R2dTextCfg *args);
// the cursor of the text `key` into `cursor`: 1, or 0 where there is no such text
int r2d_text_cursor(const R2dTextCfg *args);
// the cursor of the text `key` put at `from`: 1, or 0 where there is no such text
int r2d_text_placed(const R2dTextCfg *args);
// The step of undo or of redo that `name` names, `undo` or `redo`. Each write of the step goes to `wrote` with
// `context` after it is in the text, where `wrote` is there. 1, or 0 with the reason onto `err_msg`
int r2d_text_stepped(const R2dTextCfg *args);
// The text `key` written to its file: 1, or 0 with the reason onto `err_msg`. The first save after another program
// wrote the file refuses, and the next one writes over it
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
    void (*wrote)(const R2dTextCfg *write, void *context);
    void *context;
    Position from;
    Position to;
    const char *text;
    unsigned long long length;
    const FilePageEdit *edits_read;
    unsigned long long count;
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
    int (*lined)(const R2dTextCfg *args);
    Position (*end)(const R2dTextCfg *args);
    int (*cursor)(const R2dTextCfg *args);
    int (*placed)(const R2dTextCfg *args);
    int (*stepped)(const R2dTextCfg *args);
    int (*saved)(const R2dTextCfg *args);
    int (*modified)(const R2dTextCfg *args);
} R2dTextNs;
EMBED_TABLE_LAYOUT(R2dTextNs, opened, closed, read, spanned, whole, replaced, lined, end, cursor, placed, stepped,
                   saved, modified);
EMBED_TABLE_STORAGE R2dTextNs r2d_text EMBED_UNUSED = {
    .opened = r2d_text_opened,
    .closed = r2d_text_closed,
    .read = r2d_text_read,
    .spanned = r2d_text_spanned,
    .whole = r2d_text_whole,
    .replaced = r2d_text_replaced,
    .lined = r2d_text_lined,
    .end = r2d_text_end,
    .cursor = r2d_text_cursor,
    .placed = r2d_text_placed,
    .stepped = r2d_text_stepped,
    .saved = r2d_text_saved,
    .modified = r2d_text_modified,
};

#endif
