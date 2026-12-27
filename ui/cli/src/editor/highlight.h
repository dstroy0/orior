// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// highlight.h: the editor's colors, which the code works out here. That is a text, a line at a time, from a grammar, as
// the page's tokens.js reads one. The file highlight.c reads a grammar, highlight_store.c stores it, and
// highlight_line.c colors lines by it. A grammar is the page's own, passed over as JSON with each pattern as its source
// and flags. The code stores it under a key for the lines requested of it after.
//
// A grammar is `{ tokenizer: { root: rules, <state>: rules, ... }, <name>: [words], ... }`. The code tries each rule in
// order at each place in a line, and the first whose pattern matches there takes the match. A rule is
// `[pattern, token]`, `[pattern, token, next]` or `[pattern, { token, next }]`, after which the state changes. It can
// also be `[pattern, [token, ...]]`, with each group of the match a token of its own, or `{ include: "@state" }`, the
// rules of another state. A token is a name, or `{ cases: { "@<name>": token, "<word>": token, "@default": token } }`,
// which picks by the matched text. The token `@brackets` is a bracket's, named by the grammar's `bracketToken`, or
// `delimiter.bracket` where it gives none.
//
// That token has `.open` for the first character of one of its `brackets`, and `.close` for the second. A next of
// `@<state>` enters a state, and `@pop` leaves the one entered last. Also `@pop@<state>` leaves it and enters `<state>`
// in its place, and `@popall` returns to root. A grammar whose `perLine` is true starts every line in root. Any other
// carries its states from the end of one line to the start of the next, written as their names joined by `/`.
//
// A rule that matches nothing at a line's end and names a token puts a mark there, a token of no characters. A
// grammar's `indent`, `{ states: { <state>: <token>, ... }, tab, skip, begins: [<state>, ...] }`, runs the states that
// it names by indent. Each line's indent is its spaces and tabs before its first other character. A tab goes to the
// next multiple of `tab`, one column where it gives none. The code passes over a line that `skip` matches. Any other
// line begun with a state of `begins` on top makes its indent the statement's.
//
// A rule that enters a state of `states` saves the statement's indent with it. A line exits each such state on top of
// the stack whose indent is as deep as its own or deeper. For each state that it exits, the code puts a mark of the
// state's token at the line's start. The text's end is a line of no indent. The code puts a mark at the end of its last
// line for each state that it exits. A grammar with an `indent` writes the states that each line ends in after the
// statement's indent and `|`, each state of `states` followed by `:` and its indent
#ifndef HIGHLIGHT_H
#define HIGHLIGHT_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "embed_dispatch_layout.h"

typedef struct CliHighlightKeyCfg CliHighlightKeyCfg;
typedef struct CliHighlightKeyErrMsgCfg CliHighlightKeyErrMsgCfg;
typedef struct CliHighlightKeyJsonCfg CliHighlightKeyJsonCfg;
typedef struct CliHighlightKeyContextCfg CliHighlightKeyContextCfg;
typedef struct CliHighlightCfg CliHighlightCfg;

// the grammar at `def` in `json`, read and stored under `key` in the place of one stored there before. Returns 1, or 0
// with what in it the code does not read here reported (highlight_store.c)
int cli_highlight_store(const CliHighlightKeyJsonCfg *args);
// the `count` lines colored with the grammar stored under `key`, the first in `state` and each after in the state that
// the one before it ends in. They go into `out` as
// `{"names": [every name a token can take, the empty name first],` `"runs": [[[column, name], ...] for each line],`
// `"states": [the state each line ends in]}`.
// 1, or 0 with why given (highlight_store.c)
int cli_highlight_color(const CliHighlightKeyErrMsgCfg *args);
// One line's leaves as the colorer passes them over: the line, and its runs. Each run has the column that it starts at
// in UTF-16 units, and its token's name. It runs to the next run's column, or to `end`, the column that the colored
// line ends at. A run's name is `text` from `name_at[name[run]]`, or the empty name, the first, where the grammar gives
// none. Also the state that the line ends in, as `states` writes it. Last, the line's place among the lines of the
// call.
//
// The names and their text stay the same from the first line of a call to its last
typedef struct
{
    const char *line;
    unsigned int runs;
    const unsigned int *col;
    const unsigned int *name;
    const unsigned int *name_at;
    const char *text;
    const char *ended;
    unsigned int end;
    unsigned int at;
} CliLeaves;

typedef struct
{
    void *context;
    const CliLeaves *leaves;
} CliLeavesEachCfg;

// what the code passes each line's leaves to, in turn
typedef void (*CliLeavesEach)(const CliLeavesEachCfg *args);

// the `count` lines colored with the grammar stored under `key`, the first in `state` and each after in the state that
// the one before it ends in. The last ends the text where `ends` is 1. The code passes each line's leaves to `each`,
// and writes the state that the last ends in into `ended`. 1, or 0 with why given. The code colors the lines and runs
// `each` with no lock, on the thread of the call. Colorings run at once for as many threads as call for them
// (highlight_store.c)
int cli_highlight_leaves(const CliHighlightKeyCfg *args);
// what the code passes each name of a grammar to, with its place
typedef void (*CliNameEach)(const NameEachCfg *args);
// each name that a token of the grammar stored under `key` can take, the empty name first, passed to `each` with its
// place, in turn. Returns how many, or 0 where no grammar is under `key` (highlight_store.c)
unsigned int cli_highlight_names_each(const CliHighlightKeyContextCfg *args);
// one line's runs, written into `out` as `[column, name, column, name, ...]`, as the page reads a line's colors
// (highlight_store.c)
void cli_highlight_runs_write(const CliHighlightCfg *args);
// the grammars' own report, `<pool's bytes> <their mark> 0`, written into `out`. That is the max of the cellblock that
// the grammars and their capacities took at once (highlight_store.c)
void cli_highlight_cells_usage_write(const CliHighlightCfg *args);

// the depths of pairs, a name each. A deeper pair takes the name of its depth less that many
#define CLI_HIGHLIGHT_DEPTHS 16u
// A read of the names table of the grammar stored under `key`. The store builds the table when it stores the grammar,
// and owns it until the grammar goes. That is the grammar's names in order. Then, for each name that counts a pair's
// depth, one name for each of CLI_HIGHLIGHT_DEPTHS, with the depth after a '.'.
//
// A key with no grammar stored has the empty name alone. The field `name` is a place in the table, `text` a name to
// look up, and `out` the line that a name goes after. The field `serial` is the serial that the store built the table
// at, 0 for the empty name alone
typedef struct
{
    const char *key;
    unsigned int name;
    const char *text;
    VerbaLinea *out;
    unsigned int *serial;
} CliHighlightNamesCfg;
// how many names the table holds, its serial written into `serial` where that is not EMBED_NULL (highlight_store.c)
unsigned int cli_highlight_names_count(const CliHighlightNamesCfg *args);
// the name at `name` put after `out`: 1, or 0 where the table holds no name at `name` (highlight_store.c)
int cli_highlight_name_read(const CliHighlightNamesCfg *args);
// the place of the name `text`, the table's count where it holds no such name (highlight_store.c)
unsigned int cli_highlight_name_place(const CliHighlightNamesCfg *args);

struct CliHighlightKeyCfg
{
    const char *key;
    VerbaLinea *err_msg;
    const char *state;
    const char *const *lines;
    unsigned int count;
    int ends;
    CliLeavesEach each;
    void *context;
    VerbaLinea *ended;
};

struct CliHighlightKeyErrMsgCfg
{
    const char *key;
    VerbaLinea *err_msg;
    const char *state;
    const char *const *lines;
    unsigned int count;
    VerbaLinea *out;
};

struct CliHighlightKeyJsonCfg
{
    const char *key;
    const Json *json;
    unsigned int def;
    VerbaLinea *err_msg;
};

struct CliHighlightKeyContextCfg
{
    const char *key;
    void *context;
    CliNameEach each_name_each;
};

struct CliHighlightCfg
{
    VerbaLinea *out;
    const CliLeaves *leaves;
};

typedef struct
{
    int (*store)(const CliHighlightKeyJsonCfg *args);
} CliHighlightKeyJsonNs;
EMBED_TABLE_LAYOUT(CliHighlightKeyJsonNs, store);
EMBED_TABLE_STORAGE CliHighlightKeyJsonNs cli_highlight_key_json EMBED_UNUSED = {
    .store = cli_highlight_store,
};

typedef struct
{
    int (*color)(const CliHighlightKeyErrMsgCfg *args);
} CliHighlightKeyErrMsgNs;
EMBED_TABLE_LAYOUT(CliHighlightKeyErrMsgNs, color);
EMBED_TABLE_STORAGE CliHighlightKeyErrMsgNs cli_highlight_key_err_msg EMBED_UNUSED = {
    .color = cli_highlight_color,
};

typedef struct
{
    int (*leaves)(const CliHighlightKeyCfg *args);
} CliHighlightKeyNs;
EMBED_TABLE_LAYOUT(CliHighlightKeyNs, leaves);
EMBED_TABLE_STORAGE CliHighlightKeyNs cli_highlight_key EMBED_UNUSED = {
    .leaves = cli_highlight_leaves,
};

typedef struct
{
    unsigned int (*names_each)(const CliHighlightKeyContextCfg *args);
} CliHighlightKeyContextNs;
EMBED_TABLE_LAYOUT(CliHighlightKeyContextNs, names_each);
EMBED_TABLE_STORAGE CliHighlightKeyContextNs cli_highlight_key_context EMBED_UNUSED = {
    .names_each = cli_highlight_names_each,
};

typedef struct
{
    unsigned int (*count)(const CliHighlightNamesCfg *args);
    int (*read)(const CliHighlightNamesCfg *args);
    unsigned int (*place)(const CliHighlightNamesCfg *args);
} CliHighlightNamesNs;
EMBED_TABLE_LAYOUT(CliHighlightNamesNs, count, read, place);
EMBED_TABLE_STORAGE CliHighlightNamesNs cli_highlight_names EMBED_UNUSED = {
    .count = cli_highlight_names_count,
    .read = cli_highlight_name_read,
    .place = cli_highlight_name_place,
};

typedef struct
{
    void (*runs_write)(const CliHighlightCfg *args);
    void (*cells_usage_write)(const CliHighlightCfg *args);
} CliHighlightNs;
EMBED_TABLE_LAYOUT(CliHighlightNs, runs_write, cells_usage_write);
EMBED_TABLE_STORAGE CliHighlightNs cli_highlight EMBED_UNUSED = {
    .runs_write = cli_highlight_runs_write,
    .cells_usage_write = cli_highlight_cells_usage_write,
};

#endif
