// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// xterm.h: a shell's output read as an xterm reads it, into the text that a terminal's pane shows. The text, stored
// under `key`, is the only store. Each of the screen's rows is a line of it, and the lines above the main screen's
// first are the history. A paged text's lines are in its file and the pages, and each edit goes through them. Thus the
// pane scrolls the file. A text read whole is in the document.
//
// The xterm writes printed characters into the row at the cursor, from the output's bytes where they lie, in place of
// the characters they cover. It puts the SGR of the style of the moment before them where the line's style there is
// another. It puts back the style that was after them where characters follow. The xterm grammar plugin colors the text
// by those sequences.
//
// The control characters and the other escape sequences move the cursor, erase, insert and delete, and scroll a region.
// They also switch to the second screen that full-screen programs draw on, and ask where the cursor is and what the
// terminal is. Each is an edit of the text's lines, or of the cursor alone. A line that leaves the main screen's top as
// the whole screen scrolls joins the history where it is. The output's request to clear the history takes its lines
// out. The xterm reads past what it does not read (xterm.c).
#ifndef TERMINAL_XTERM_H
#define TERMINAL_XTERM_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "embed_dispatch_layout.h"

typedef struct TerminalXtermSizeCfg TerminalXtermSizeCfg;
typedef struct TerminalXtermRetainCfg TerminalXtermRetainCfg;
typedef struct TerminalXtermLineCfg TerminalXtermLineCfg;
typedef struct TerminalXtermCfg TerminalXtermCfg;
typedef struct TerminalXtermBytesCfg TerminalXtermBytesCfg;
typedef struct TerminalXtermSpansCfg TerminalXtermSpansCfg;

// a style's weight and marks, a bit each
#define TERMINAL_BOLD 0x01u
#define TERMINAL_DIM 0x02u
#define TERMINAL_ITALIC 0x04u
#define TERMINAL_UNDERLINE 0x08u
#define TERMINAL_INVERSE 0x10u
#define TERMINAL_STRIKE 0x20u

// a color: the default, one of the 256 by its index in the low byte, or red, green and blue in the low three bytes
#define TERMINAL_COLOR_DEFAULT 0u
#define TERMINAL_COLOR_INDEXED 0x01000000u
#define TERMINAL_COLOR_DIRECT 0x02000000u
#define TERMINAL_COLOR_TYPE 0xff000000u

// the max bytes of an operating-system command read, and the bytes the xterm answers the shell between two reads of
// its answer
#define TERMINAL_COMMAND_MAX 4096u
#define TERMINAL_ANSWER_MAX 256u

// A style: its colors and its marks
typedef struct
{
    unsigned int foreground;
    unsigned int background;
    unsigned int marks;
} TerminalStyle;

// The cursor as the xterm saves it: its column and row, its style, and whether the next character wraps first
typedef struct
{
    unsigned int x;
    unsigned int y;
    TerminalStyle style;
    int wrap_pending;
} TerminalCursor;

// An xterm: its size, and the key of the text it writes into, EMBED_NULL before the text goes into the store. Also
// whether that text has pages. Also its edits since they last went through to its file, and the main screen's first
// line, with the history the lines above it. Also the first line of the screen that it draws on, the main screen's or
// the second's after it. Then the command in its read and the answer for the shell, each in its own bytes.
//
// Then the folder that takes the path of a folder that the shell reports, EMBED_NULL for none, and its bytes. With it
// go whether the shell reported a folder since the terminal last read it, and whether it ever did. Then the cursor, the
// region that scrolls and the saved cursor, and the modes. Then where the read of the output is, and the bytes of a
// character cut across two writes. Then whether the text or the cursor moved since the window last drew them. Last,
// whether the text refused an edit, after which the xterm writes no more bytes into it
typedef struct
{
    unsigned int columns;
    unsigned int rows;
    const char *key;
    int paged;
    unsigned long long edits;
    unsigned long long history;
    unsigned long long base;
    int second;
    unsigned char command[TERMINAL_COMMAND_MAX];
    unsigned int command_size;
    unsigned char answer[TERMINAL_ANSWER_MAX];
    unsigned int answer_size;
    char *folder;
    unsigned long long folder_size;
    int folder_reported;
    int folder_known;
    TerminalCursor cursor;
    TerminalCursor saved;
    unsigned int top;
    unsigned int bottom;
    int application_cursor;
    int wraps;
    int cursor_displayed;
    int bracketed_paste;
    int inserts;
    unsigned int state;
    unsigned int ending;
    unsigned int character_bytes_left;
    unsigned int character_size;
    unsigned char character[4];
    int moved;
    int refused;
} TerminalXterm;

// An xterm `columns` wide and `rows` tall, with its cursor home. It writes into the text under `key`, with pages where
// `paged`. Its main screen starts at the line `history`, and the text holds that many lines and the screen's rows after
// them. It writes the path of a folder that the shell reports into the `folder_size` bytes at `folder`. 1, or 0 where
// the call could not get its cell
int terminal_xterm_init(const TerminalXtermSizeCfg *args);
// the xterm resized, with the text's rows. A shorter main screen loses rows from its top into the history while the
// cursor would fall off its foot. The rest go from its foot. A taller screen gets its new rows at its foot. 1, or 0
// where the text refused
int terminal_xterm_resize(const TerminalXtermSizeCfg *args);
// the history's lines beyond its last `retain` taken out of the text from its first line, with the screen kept where it
// was among the rest. The call returns how many it took out
unsigned long long terminal_xterm_trim(const TerminalXtermRetainCfg *args);
// the units of the text's line `line`, read through the pages for a paged text. They are in a cell of the temporary
// tier that the caller gives back with buf_release, and their count goes into `count`. The cell, or EMBED_NULL
// with the count 0 where the line has no units or the cells cannot meet them
unsigned short *terminal_xterm_line_units_alloc(const TerminalXtermLineCfg *args);
// `size` bytes of a shell's output read into the text, a character or a sequence cut by the end read on with the next
void terminal_xterm_write(const TerminalXtermBytesCfg *args);
// the place among a row's `count` units at `units` where the character of column `column` starts, the sequences before
// it passed over: `count` where the row's characters end first
typedef struct
{
    const unsigned short *units;
    unsigned long long count;
    unsigned int column;
} TerminalXtermUnitsCfg;
unsigned long long terminal_xterm_column_unit(const TerminalXtermUnitsCfg *args);
// the `size` bytes at `bytes` with the escape sequences among them taken out in place, the characters after each moved
// up: the count of the bytes left
typedef struct
{
    unsigned char *bytes;
    unsigned long long size;
} TerminalXtermPlainCfg;
unsigned long long terminal_xterm_plain(const TerminalXtermPlainCfg *args);
// Each run of the `size` bytes at `text` between two escape sequences goes to `each` with `context`, in order. The
// text stays as it is
typedef struct
{
    const char *text;
    unsigned long long size;
    void (*each)(const EachTextLengthCfg *args);
    void *context;
} TerminalXtermPlainEachCfg;
void terminal_xterm_plain_each(const TerminalXtermPlainEachCfg *args);
// A span of a line's plain text in one style: the place of its first byte among the plain bytes, and its bytes. Also
// its color: the index of one of the sixteen, or TERMINAL_SPAN_PLAIN for the default and every other. Last, whether
// it is bold
#define TERMINAL_SPAN_PLAIN 256u
typedef struct
{
    unsigned int offset;
    unsigned int length;
    unsigned int color;
    int bold;
} TerminalXtermSpan;
// the `size` bytes of one line at `text`, read through the SGR walk that the screen's write uses. The call writes the
// bytes without the escape sequences into `plain_out`, `plain_capacity` at max, and their count into `plain_size_out`.
// It writes a span into `spans_out` for each run whose color or weight is not the plain style's, `spans_capacity` at
// max. A run that the spans cannot meet stays plain. The call returns the count of the spans
unsigned int terminal_xterm_spans(const TerminalXtermSpansCfg *args);

struct TerminalXtermSizeCfg
{
    TerminalXterm *xterm;
    unsigned int columns;
    unsigned int rows;
    const char *key;
    int paged;
    unsigned long long history;
    char *folder;
    unsigned long long folder_size;
};

struct TerminalXtermRetainCfg
{
    TerminalXterm *xterm;
    unsigned long long retain;
};

struct TerminalXtermLineCfg
{
    const TerminalXterm *xterm_read;
    unsigned long long line;
    unsigned long long *count;
};

struct TerminalXtermCfg
{
    TerminalXterm *xterm;
};

struct TerminalXtermBytesCfg
{
    TerminalXterm *xterm;
    const unsigned char *bytes;
    unsigned long long size;
};

struct TerminalXtermSpansCfg
{
    const char *text;
    unsigned long long size;
    char *plain_out;
    unsigned long long plain_capacity;
    unsigned long long *plain_size_out;
    TerminalXtermSpan *spans_out;
    unsigned int spans_capacity;
};

typedef struct
{
    unsigned short *(*units_alloc)(const TerminalXtermLineCfg *args);
} TerminalXtermLineNs;
EMBED_TABLE_LAYOUT(TerminalXtermLineNs, units_alloc);
EMBED_TABLE_STORAGE TerminalXtermLineNs terminal_xterm_line EMBED_UNUSED = {
    .units_alloc = terminal_xterm_line_units_alloc,
};

typedef struct
{
    unsigned long long (*trim)(const TerminalXtermRetainCfg *args);
} TerminalXtermRetainNs;
EMBED_TABLE_LAYOUT(TerminalXtermRetainNs, trim);
EMBED_TABLE_STORAGE TerminalXtermRetainNs terminal_xterm_retain EMBED_UNUSED = {
    .trim = terminal_xterm_trim,
};

typedef struct
{
    int (*init)(const TerminalXtermSizeCfg *args);
    int (*resize)(const TerminalXtermSizeCfg *args);
} TerminalXtermSizeNs;
EMBED_TABLE_LAYOUT(TerminalXtermSizeNs, init, resize);
EMBED_TABLE_STORAGE TerminalXtermSizeNs terminal_xterm_size EMBED_UNUSED = {
    .init = terminal_xterm_init,
    .resize = terminal_xterm_resize,
};

typedef struct
{
    void (*write)(const TerminalXtermBytesCfg *args);
} TerminalXtermBytesNs;
EMBED_TABLE_LAYOUT(TerminalXtermBytesNs, write);
EMBED_TABLE_STORAGE TerminalXtermBytesNs terminal_xterm_bytes EMBED_UNUSED = {
    .write = terminal_xterm_write,
};

typedef struct
{
    unsigned int (*spans)(const TerminalXtermSpansCfg *args);
} TerminalXtermSpansNs;
EMBED_TABLE_LAYOUT(TerminalXtermSpansNs, spans);
EMBED_TABLE_STORAGE TerminalXtermSpansNs terminal_xterm_spans_table EMBED_UNUSED = {
    .spans = terminal_xterm_spans,
};

#endif
