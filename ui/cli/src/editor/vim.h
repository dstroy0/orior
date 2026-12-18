// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vim.h: Vim's keys for the editor's views, where the setting vim turns them on. The view asks this module first about
// each key and each typed text. What this module does not take goes to the view's own keys. In insert mode, that is
// every key but Escape and Ctrl+[. In the other modes, it is every key pressed with Ctrl that Vim has no use for.
//
// Normal mode takes a count before a command, and `"x` before it for the register x. The register `"` takes every yank
// and delete, and `0` takes the last yank.
//
// The motions are these:
//
// - `h j k l` and the arrows, `w b e` and `W B E`, `0 ^ $`, and `gg` and `G`.
// - `f F t T` to a character on the line, and `; ,` to go to it again.
// - `%` to the bracket that pairs with the next on the line, and `{ }` to the empty line before or after.
// - `n N` to the next or the last place of the search, and Ctrl+D Ctrl+U by half the view's rows.
//
// The operators `d c y > <` act on a motion, or on a text object. A text object is `iw aw iW aW`, or `i` or `a` before
// a double or a single quote, a backtick, or one of `( ) b [ ] { } B < >`. Doubled, an operator acts on whole lines.
// Then come `x X D C Y s S J ~ r`, `p P`, `u` and Ctrl+R, `i a I A o O`, `v V`, `/ ? * #`, and `.`. The command `.`
// does the last change again, with the text typed in insert mode after it.
//
// Visual mode, from `v`, and visual line mode, from `V`, move the end of the selection by the motions. They take a text
// object, swap the ends with `o`, and act on the selection with `d c y > < ~ J p`, `x` and `s`. Every edit is one of
// the view's own steps. Thus undo and the save point stay the view's, and every search goes through the view's find.
// The registers, the typed keys and every sentence are in one text cell (vim.c, vim_parse.c, vim_motions.c,
// vim_objects.c, vim_commands.c, vim_visual.c; the view's steps in view.c).
#ifndef VIM_H
#define VIM_H
#include "../../../../includes/machine/state.h"
#include "../../../../includes/editor/document.h"
#include "embed_dispatch_layout.h"

typedef struct CliVimCfg CliVimCfg;
typedef struct CliViewVimCfg CliViewVimCfg;

// the modes: normal, insert, visual and visual line
#define CLI_VIM_NORMAL 0u
#define CLI_VIM_INSERT 1u
#define CLI_VIM_VISUAL 2u
#define CLI_VIM_LINE 3u

// What the window draws for Vim on a view. It holds whether Vim's keys are on, the mode, and whether the caret is a
// block a cell wide, as in every mode but insert. Also the label, `label_length` bytes: the mode in capitals, and after
// a space the typed keys of the command so far. Last, whether the search prompt is open, whether it searches back, from
// `?`, and its text, `prompt_length` bytes. The label and the prompt stay in the module's text cell until its next
// input
typedef struct
{
    int on;
    unsigned int mode;
    int block;
    const char *label;
    unsigned long long label_length;
    int prompt_open;
    int prompt_back;
    const char *prompt;
    unsigned long long prompt_length;
} CliVimShape;

// Vim begun. The call reads the setting vim among `entries`, "true" for on. Every view takes it where `set` did not
// turn it
void cli_vim_begin(const CliVimCfg *args);
// Vim's keys turned on or off for the view under `key`, with the mode normal and the prompt closed either way. Where
// `key` is NULL, the call turns them for every view, and turns the setting itself
void cli_vim_set(const CliVimCfg *args);
// the view under `key` closed, with its record and its texts let go
void cli_vim_close(const CliVimCfg *args);
// the key `name`, as the window names a key, offered to Vim for the view under `key`. 1 where Vim took it, 0 where it
// is the view's
int cli_vim_key(const CliVimCfg *args);
// `length` bytes of typed `text` offered to Vim. 1 where Vim took them, into the prompt or as the keys of a command. 0
// in insert mode, where the view types them, and the change in progress takes them for `.`
int cli_vim_text(const CliVimCfg *args);
// what the window draws for the view under `key`, with the shape off where Vim's keys are off for it. It is the
// module's shape, read anew at each call, with no cell taken
const CliVimShape *cli_vim_shape(const CliVimCfg *args);
struct CliVimCfg
{
    const char *key;
    const char *name;
    const char *text;
    unsigned long long length;
    int on;
    const CliStateEntries *entries;
    VerbaLinea *err_msg;
};

typedef struct
{
    void (*begin)(const CliVimCfg *args);
    void (*set)(const CliVimCfg *args);
    void (*close)(const CliVimCfg *args);
    int (*key)(const CliVimCfg *args);
    int (*text)(const CliVimCfg *args);
    const CliVimShape *(*shape)(const CliVimCfg *args);
} CliVimNs;
EMBED_TABLE_LAYOUT(CliVimNs, begin, set, close, key, text, shape);
EMBED_TABLE_STORAGE CliVimNs cli_vim_view EMBED_UNUSED = {
    .begin = cli_vim_begin,
    .set = cli_vim_set,
    .close = cli_vim_close,
    .key = cli_vim_key,
    .text = cli_vim_text,
    .shape = cli_vim_shape,
};

// The view's own steps that Vim acts through, defined beside the views (view.c). Each acts on the view under `key`, and
// answers 0, or nothing, where no view is open under the key.
//
// how many lines its text has
unsigned long long cli_view_vim_lines(const CliViewVimCfg *args);
// the units of its line `line`, copied into a temporary cell, and their count into `count`. NULL past the last line, or
// where the call could not take the cell
const unsigned short *cli_view_vim_line(const CliViewVimCfg *args);
// the copy that cli_view_vim_line made, given back as `units`
void cli_view_vim_line_end(const CliViewVimCfg *args);
// how many rows it shows
unsigned int cli_view_vim_rows(const CliViewVimCfg *args);
// the bytes of UTF-8 that the span from `from` to `to` takes
unsigned long long cli_view_vim_span_bytes(const CliViewVimCfg *args);
// the UTF-8 of the span from `from` to `to`, written into `out`
void cli_view_vim_span(const CliViewVimCfg *args);
// the span from `from` to `to` replaced by `length` bytes of `text`, a step of its own, with the cursor after the text.
// 1, or 0 with why written into `err_msg`
int cli_view_vim_edit(const CliViewVimCfg *args);
// the lines from `from.line` to `to.line` a step of indentation deeper where `deeper`, else a step shallower, a step of
// its own. 1, or 0 with why
int cli_view_vim_indent(const CliViewVimCfg *args);
// the cursor put at `cursor` and the anchor at `anchor`, and the view's top goes with them
void cli_view_vim_place(const CliViewVimCfg *args);
// the last step undone, or the next done again where `redo`. 1, or 0 with why
int cli_view_vim_step(const CliViewVimCfg *args);
// the next place from `from` where the view's find finds `length` bytes of `text`. It reads them as a pattern, and as
// the text itself where the pattern reads as none. With `word_text`, it finds a whole word. Where `back`, it goes back
// before `from`, round the text's ends. 1 with the place into `place`, or 0 where it finds none
int cli_view_vim_find(const CliViewVimCfg *args);
struct CliViewVimCfg
{
    const char *key;
    unsigned long long line;
    unsigned long long *count;
    CliPosition from;
    CliPosition to;
    const char *text;
    unsigned long long length;
    CliPosition cursor;
    CliPosition anchor;
    int deeper;
    int redo;
    int back;
    int word_text;
    CliPosition *place;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const unsigned short *units;
};

typedef struct
{
    unsigned long long (*lines)(const CliViewVimCfg *args);
    const unsigned short *(*line)(const CliViewVimCfg *args);
    void (*line_end)(const CliViewVimCfg *args);
    unsigned int (*rows)(const CliViewVimCfg *args);
    unsigned long long (*span_bytes)(const CliViewVimCfg *args);
    void (*span)(const CliViewVimCfg *args);
    int (*edit)(const CliViewVimCfg *args);
    int (*indent)(const CliViewVimCfg *args);
    void (*place)(const CliViewVimCfg *args);
    int (*step)(const CliViewVimCfg *args);
    int (*find)(const CliViewVimCfg *args);
} CliViewVimNs;
EMBED_TABLE_LAYOUT(CliViewVimNs, lines, line, line_end, rows, span_bytes, span, edit, indent, place, step, find);
EMBED_TABLE_STORAGE CliViewVimNs cli_view_vim EMBED_UNUSED = {
    .lines = cli_view_vim_lines,
    .line = cli_view_vim_line,
    .line_end = cli_view_vim_line_end,
    .rows = cli_view_vim_rows,
    .span_bytes = cli_view_vim_span_bytes,
    .span = cli_view_vim_span,
    .edit = cli_view_vim_edit,
    .indent = cli_view_vim_indent,
    .place = cli_view_vim_place,
    .step = cli_view_vim_step,
    .find = cli_view_vim_find,
};

#endif
