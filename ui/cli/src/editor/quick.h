// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// quick.h: the quick open along the top of the window. It reads the typed text by its first character:
//
// - by default, a file of the tree, with the files opened last first. `path:line:column` goes to that place.
// - `>` for the menus' commands, with the ones run last first.
// - `:` for a line of the open file, as `:line:column`.
// - `@` for what the open file declares.
// - `#` for what any file of the tree declares.
//
// Quick Open reads the typed text as all of these at once, CLI_QUICK_EACH of each under its heading. They are
// the files, what the tree declares, and the commands. This file holds the typed text with its caret, the rows, the
// chosen row and the rows scrolled off the top. The rows are in one cell with their size, each a set of offsets into
// its text and its marks. The window draws them and passes the input on (cli_quick.c).
#ifndef QUICK_H
#define QUICK_H
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/program/command_line/commands.h"
#include "embed_dispatch_layout.h"

typedef struct CliQuickCfg CliQuickCfg;

// what the quick open reads: files, commands, a line, what the open file declares, what the tree declares, and all at
// once for Quick Open
#define CLI_QUICK_FILES 0u
#define CLI_QUICK_COMMANDS 1u
#define CLI_QUICK_LINE 2u
#define CLI_QUICK_SYMBOLS 3u
#define CLI_QUICK_TREE 4u
#define CLI_QUICK_EVERYWHERE 5u

// the types of row: a file, a command, a line, a declaration, and a heading that the keys step past. Also a sentence
// that goes nowhere, and the last row while the call reads the tree, which asks for the rows again
#define CLI_QUICK_ROW_FILE 0u
#define CLI_QUICK_ROW_COMMAND 1u
#define CLI_QUICK_ROW_LINE 2u
#define CLI_QUICK_ROW_SYMBOL 3u
#define CLI_QUICK_ROW_HEADING 4u
#define CLI_QUICK_ROW_TEXT 5u
#define CLI_QUICK_ROW_READING 6u

// what a choice opens: nothing, a file at a place, or a command
#define CLI_QUICK_CHOSE_NONE 0u
#define CLI_QUICK_CHOSE_PATH 1u
#define CLI_QUICK_CHOSE_COMMAND 2u

// the max rows, and the rows of each type that Quick Open shows. Also the milliseconds between the asks for the
// rows again while the call reads the tree. Also the milliseconds that two presses of Shift come within to open Quick
// Open. Last, the max typed bytes, the max marks of one row's label and detail together, and the row `at` that is
// for the chosen row
#define CLI_QUICK_MAX 200u
#define CLI_QUICK_EACH 8u
#define CLI_QUICK_AGAIN_MS 250ULL
#define CLI_QUICK_SHIFT_MS 400ULL
#define CLI_QUICK_TEXT_MAX 512u
#define CLI_QUICK_MARKS 32u
#define CLI_QUICK_CHOSEN 0xFFFFFFFFu

// A row as the window draws it, copied out of the rows' cell. It holds its type, its label, and its detail drawn
// quieter after it. Also the keys of a command at the right end, each with its end, with its bytes. Last, the marks of
// the characters that matched: pairs of a byte offset and bytes, `label_mark_count` pairs into the label and
// `detail_mark_count` into the detail
typedef struct
{
    unsigned int type;
    char label[PATH_MAX_LEN];
    unsigned long long label_length;
    char detail[PATH_MAX_LEN];
    unsigned long long detail_length;
    char keys[LABEL_MAX_LEN];
    unsigned long long keys_length;
    unsigned int label_marks[2u * CLI_QUICK_MARKS];
    unsigned int label_mark_count;
    unsigned int detail_marks[2u * CLI_QUICK_MARKS];
    unsigned int detail_mark_count;
} CliQuickRow;

// What the box shows: whether it is open, what it reads, and the typed text with its bytes and the caret's byte. Also
// the sentence that the field shows while the text is empty, with its bytes. Then how many rows, and the chosen row.
// Last, the rows scrolled off the top, with the chosen in sight of the `displayed` rows that the box shows
typedef struct
{
    int open;
    unsigned int mode;
    const char *text;
    unsigned long long length;
    unsigned long long caret;
    const char *placeholder;
    unsigned long long placeholder_length;
    unsigned int rows;
    unsigned int chosen;
    unsigned int scroll;
} CliQuickView;

// What a choice opens: its type, and a file's path from the tree's top and the place in it where `placed`. Or a
// command's word and its keys. Each text stays until the next choice
typedef struct
{
    unsigned int type;
    const char *path;
    Position place;
    int placed;
    const char *command;
    const char *keys;
} CliQuickChoice;

// the quick open opened by the command `command`: palette, file, symbol, symbol-tree, line, search-everywhere or
// recent-files. It is for the tree at `root` and the displayed view under `key`, EMBED_NULL for none. `length` bytes of
// `text` go after what the command reads, with `displayed` rows in the box, at `now_ms`. 1, or 0 where the command is
// none of these
int cli_quick_open(const CliQuickCfg *args);
// `length` bytes of `text` typed at the caret at `now_ms`. A control character and what follows it stay out
void cli_quick_type(const CliQuickCfg *args);
// the key `name`. With the box open, Backspace, Delete, Left, Right, Home, End and Mod+V edit the text and move the
// caret. With the box closed, the keys of one of the commands above open it as that command does. 1 where the box took
// the key
int cli_quick_key(const CliQuickCfg *args);
// the chosen row moved `by` rows. Past a heading it moves on the same way, and it goes back where nothing is past it.
// The rows scroll `scroll_by` rows, with the chosen in sight of the `displayed` rows
void cli_quick_step(const CliQuickCfg *args);
// the row `at` into `row_out`. 1, or 0 past the rows
int cli_quick_row(const CliQuickCfg *args);
// what the box shows, into `view_out`
void cli_quick_view(const CliQuickCfg *args);
// the row `at`, or the chosen one where `at` is CLI_QUICK_CHOSEN, chosen. What it opens goes into `choice_out`. The
// file or the command goes first among the recent, and the box closes. 1, or 0 where the row opens nothing, with the
// box still open
int cli_quick_choose(const CliQuickCfg *args);
// at `now_ms`, the rows asked for again, where the call read the tree when it asked for them and CLI_QUICK_AGAIN_MS
// passed. The chosen row stays chosen where it does not move. 1 where the call asked again
int cli_quick_again(const CliQuickCfg *args);
// when the call next asks for the rows, 0 for never
unsigned long long cli_quick_deadline_ms(const CliQuickCfg *args);
// the key `name` at `now_ms` for the double Shift. Shift a second time within CLI_QUICK_SHIFT_MS of the first, with no
// other key between, opens Quick Open for `root` and `key` with `displayed` rows. 1 where it opened
int cli_quick_shift(const CliQuickCfg *args);
// the box closed, with its cells released
void cli_quick_close(const CliQuickCfg *args);
// Whether Go to File matches the query's characters in order anywhere in a path, as it does at the start. Then that
// match turned `on`, or off, where a file answers only where its path holds the characters in a row
int cli_quick_fuzzy(void);
void cli_quick_fuzzy_set(const CliQuickCfg *args);
struct CliQuickCfg
{
    int on;
    const char *command;
    const char *root;
    const char *key;
    const char *text;
    unsigned long long length;
    const char *name;
    unsigned int at;
    int by;
    int scroll_by;
    unsigned int displayed;
    unsigned long long now_ms;
    CliQuickRow *row_out;
    CliQuickView *view_out;
    CliQuickChoice *choice_out;
};

typedef struct
{
    int (*open)(const CliQuickCfg *args);
    void (*type)(const CliQuickCfg *args);
    int (*key)(const CliQuickCfg *args);
    void (*step)(const CliQuickCfg *args);
    int (*row)(const CliQuickCfg *args);
    void (*view)(const CliQuickCfg *args);
    int (*choose)(const CliQuickCfg *args);
    int (*again)(const CliQuickCfg *args);
    unsigned long long (*deadline_ms)(const CliQuickCfg *args);
    int (*shift)(const CliQuickCfg *args);
    void (*close)(const CliQuickCfg *args);
} CliQuickNs;
EMBED_TABLE_LAYOUT(CliQuickNs, open, type, key, step, row, view, choose, again, deadline_ms, shift, close);
EMBED_TABLE_STORAGE CliQuickNs cli_quick EMBED_UNUSED = {
    .open = cli_quick_open,
    .type = cli_quick_type,
    .key = cli_quick_key,
    .step = cli_quick_step,
    .row = cli_quick_row,
    .view = cli_quick_view,
    .choose = cli_quick_choose,
    .again = cli_quick_again,
    .deadline_ms = cli_quick_deadline_ms,
    .shift = cli_quick_shift,
    .close = cli_quick_close,
};

#endif
