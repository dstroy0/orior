// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols.h: what the files of a tree declare, for Go to Symbol in Workspace and Quick Open. The call reads each
// file off the leaves of the grammar of the plugin that its extension opens it as (symbols_read.c). The filesystem is
// the tree's trunk and its files are its branches, each stored under its closest parent with its declarations and its
// stamp. The call lists and walks it one time as it opens, on a thread of its own. A search requested meanwhile answers
// from what the walk reached so far, and reports so. Each change after that joins, leaves or walks the one branch that
// it names (symbols.c)
#ifndef SYMBOLS_H
#define SYMBOLS_H
#include "../../../../includes/symbols/symbols_calls.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../command_line/cli_internal.h"
#include "../text/edits.h"
#include "embed_dispatch_layout.h"

// one usage of a name: the tree's file it is in, by its path in the tree, and its line counted from 0. Its span from
// `from` to `to` in UTF-16 units, and its line's text, `length` bytes. Then the editor's text of the tree's file at
// `path`, with its size into `size`. The caller gives the cell back with g_platform_guard->buf_release. NULL
// where the editor has no text of the file
typedef void (*CliUsage)(const CliUsageCfg *args);
typedef char *(*CliOpenText)(const CliOpenTextCfg *args);
// the usages of the name at `line`, `col` in UTF-16 units of the tree's file at `path`, each passed to `each`. The
// place's own usage goes too. Each file's text comes from `open_text`, else from the disk. For a local or a parameter,
// the usages are the leaves of its name in the function that declares it. For any other name, they are its leaves with
// the same definition in effect as the place. Where `across` is 0 they come from the file at `path` alone, else from
// every file of the tree.
//
// 1, or 0 with nothing passed on where the place names no name. 0 also where the tree knows no definition of it. -1
// with why where the cells cannot meet it (symbols_usages.c)
int cli_symbols_usages(const CliSymbolsPathContextCfg *args);
// the definition in effect of the name at `line`, `col` in UTF-16 units of the tree's file at `path`, passed to `each`
// as a usage. For a local or a parameter, it is the first leaf in the function that declares it. For any other name, it
// is the leaf on the line of the define in effect, or of the first declaration the walk met. That leaf is in the
// declaration's own file. Each file's text comes from `open_text`.
//
// 1, or 0 with nothing passed on where the place names no name or the tree knows no definition of it. A define from the
// compile database has no definition here. -1 with why where the cells cannot meet it (symbols_usages.c)
int cli_symbols_definition(const CliSymbolsPathContextCfg *args);
// the names that complete the word that ends at `line`, `col` in UTF-16 units of `size` bytes of `text`. The text is
// the editor's text of the tree's file at `path`. Each name goes to `each` once, with what it is and its line. First
// come the names of the file's branch in the tree, as its last walk or save joined them. Then come the names on the
// line under edit, a parameter or a local by its leaf.
//
// Each name begins with the word, and all names go where no word ends there. The call reads no text past the line under
// edit. 1, or 0 with why where the cells cannot meet the names (symbols_complete.c)
int cli_symbols_complete(const CliSymbolsPathTextSizeCfg *args);
// one hint: the line and the column in UTF-16 units it comes before. Then the name of the parameter that takes the
// argument there, `length` bytes
typedef void (*CliHinted)(const CliHintedCfg *args);
// the hints on the lines `from` to `to` of `size` bytes of `text`, the editor's text of the tree's file at `path`. At
// each call there, a hint comes before each argument. It names the parameter of the call's definition in effect that
// takes the argument. A hint needs a parameter with a name, and an argument other than that name alone. Each hint goes
// to `each` in the order of the text. 1, or 0 with why where the cells cannot meet it (symbols_hints.c)
int cli_symbols_hints(const CliSymbolsPathTextSizeContextCfg *args);
// a place in a file: its line counted from 0 and its column in UTF-16 units
typedef struct
{
    unsigned int line;
    unsigned int col;
} CliSymbolPosition;
typedef struct
{
    void *context;
    const char *path;
    unsigned int line;
    unsigned int from;
    unsigned int to;
    const char *name;
    unsigned long long length;
    const CliSymbolPosition *sites;
    unsigned int count;
} CliCallReachedCfg;

// one function a call hierarchy reaches: the tree's file that declares it, by its path in the tree. Its name's line,
// and its span there from `from` to `to` in UTF-16 units. Its name, `length` bytes, and the places of the calls that
// lead there, `count` of them
typedef void (*CliCallReached)(const CliCallReachedCfg *args);
// the call hierarchy over the tree's files. Each file's text comes from `open_text`, else from the disk. The first call
// passes to `each` the function of the file at `path` with its name or body on line `line`, with no calls. The second
// passes each function that calls the function named on that line, with the places of its calls in its file. A call is
// a usage of the name with a bracket `(` after it.
//
// The third passes each function it calls, with the places of those calls. Each of those is the definition in effect of
// a call in its body. A function is a region that a bracket `{` opens at no depth. Its head has a bracket `(` after a
// leaf that declares its name. Each returns 1, 0 where no function is there, or -1 with why (symbols_calls.c)
int cli_symbols_function_at(const CliSymbolsPathContextLineCfg *args);
int cli_symbols_callers(const CliSymbolsPathContextLineCfg *args);
int cli_symbols_callees(const CliSymbolsPathContextLineCfg *args);
typedef struct
{
    void *context;
    CliSymbolPosition from;
    CliSymbolPosition to;
} CliSpannedCfg;

// one span Expand Selection steps through, from `from` to `to`
typedef void (*CliSpanned)(const CliSpannedCfg *args);
// the spans of `size` bytes of `text`, the editor's text of the tree's file at `path`, that contain `from` to `to` and
// are more than it. Each goes to `each` once, the least first. First is the leaf the place is in. Then each bracket
// pair around it, inside its brackets and with them. Then the statement it is in among a region's, and each region with
// its head. Last is the whole text.
//
// The roles the grammar names give each span. 1, or 0 with why where the cells cannot meet them (symbols_spans.c)
int cli_symbols_spans(const CliSymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg *args);
// the bracket pair at `at` in `size` bytes of `text`, the editor's text of the tree's file at `path`. The first line
// starts in its grammar's `state`. The bracket that ends at the place goes into `pair[0]`, else the bracket that starts
// there. Its other bracket goes into `pair[1]`.
//
// Each is a leaf that opens or closes by the roles its grammar names. A string's leaf or a comment's leaf is no
// bracket. The pairs are the pairs of the spans. 1, or 0 where no bracket of a pair is there. A mark of no characters
// closes no pair. 0 also where the cells cannot meet the leaves (symbols_spans.c)
int cli_symbols_pair(const CliSymbolsPathTextSizeStateCfg *args);
// the roles a token's name gives it in a walk, read off its segments as for a leaf. It opens a region, or it closes
// one. It closes a bracket pair, ends a statement, or divides one. It is a bare name and has no other role. It declares
// a local, or a parameter.
//
// It ends a statement, or it is a directive's. It is an operator on memory that binds no two values, and the name after
// it comes through it. It opens a pair whose depth it counts, or it closes one. It names a thing, with any other role
// too. It is a string's or a comment's, and then it has no other role (symbols_leaves.c)
#define CLI_ROLE_REGION_OPENS 0x01u
#define CLI_ROLE_REGION_CLOSES 0x02u
#define CLI_ROLE_CLOSING 0x04u
#define CLI_ROLE_NAME 0x08u
#define CLI_ROLE_LOCAL 0x10u
#define CLI_ROLE_PARAMETER 0x20u
#define CLI_ROLE_ENDS 0x40u
#define CLI_ROLE_REACHES 0x80u
#define CLI_ROLE_DEPTH_OPENS 0x100u
#define CLI_ROLE_DEPTH_CLOSES 0x200u
#define CLI_ROLE_WORD 0x400u
#define CLI_ROLE_QUOTED 0x800u
// the roles that count the depth of a pair
#define CLI_ROLE_PAIR (CLI_ROLE_DEPTH_OPENS | CLI_ROLE_DEPTH_CLOSES)
unsigned int cli_symbols_name_roles(const CliSymbolsQueryCfg *args);

struct CliSymbolsPathTextCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    unsigned int first;
    unsigned int last;
    const unsigned int *opener;
    unsigned int openers;
};

struct CliSymbolsPathContextCfg
{
    const char *path;
    void *context;
    unsigned int line;
    unsigned int col;
    VerbaLinea *err_msg;
    int across;
    CliOpenText open_text;
    void *open_text_context;
    CliUsage each_usage;
};

struct CliSymbolsPathTextSizeContextCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    void *context;
    VerbaLinea *err_msg;
    unsigned int from;
    unsigned int to;
    CliHinted each_hinted;
};

struct CliSymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    void *context;
    VerbaLinea *err_msg;
    CliSymbolPosition from_symbol_position;
    CliSymbolPosition to_symbol_position;
    CliSpanned each_spanned;
};

struct CliSymbolsPathContextLineCfg
{
    const char *path;
    void *context;
    unsigned int line;
    VerbaLinea *err_msg;
    CliOpenText open_text;
    void *open_text_context;
    CliCallReached each;
};

struct CliSymbolsPathTextSizeStateCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    const char *state;
    CliSymbolPosition at_symbol_position;
    CliSymbolPosition *pair;
    int *bracket_pointer; /**< Set to whether a bracket is at the position, where the caller gives one. */
};

typedef struct
{
    void (*declare)(const CliSymbolsPathTextSizeCfg *args);
    int (*complete)(const CliSymbolsPathTextSizeCfg *args);
} CliSymbolsPathTextSizeNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathTextSizeNs, declare, complete);
EMBED_TABLE_STORAGE CliSymbolsPathTextSizeNs cli_symbols_path_text_size EMBED_UNUSED = {
    .declare = cli_symbols_declare,
    .complete = cli_symbols_complete,
};

typedef struct
{
    int (*score)(const CliSymbolsQueryCfg *args);
    unsigned int (*name_roles)(const CliSymbolsQueryCfg *args);
} CliSymbolsQueryNs;
EMBED_TABLE_LAYOUT(CliSymbolsQueryNs, score, name_roles);
EMBED_TABLE_STORAGE CliSymbolsQueryNs cli_symbols_query EMBED_UNUSED = {
    .score = cli_symbols_score,
    .name_roles = cli_symbols_name_roles,
};

typedef struct
{
    int (*tree_is_list)(const CliSymbolsRootCfg *args);
    void (*tree_mirror)(const CliSymbolsRootCfg *args);
    void (*tree_walk)(const CliSymbolsRootCfg *args);
    void (*tree_branches_walk)(const CliSymbolsRootCfg *args);
} CliSymbolsRootNs;
EMBED_TABLE_LAYOUT(CliSymbolsRootNs, tree_is_list, tree_mirror, tree_walk, tree_branches_walk);
EMBED_TABLE_STORAGE CliSymbolsRootNs cli_symbols_root EMBED_UNUSED = {
    .tree_is_list = cli_tree_is_list,
    .tree_mirror = cli_tree_mirror,
    .tree_walk = cli_tree_on_walk,
    .tree_branches_walk = cli_tree_branches_walk,
};

typedef struct
{
    void (*tree_files_count)(const CliSymbolsCountCfg *args);
} CliSymbolsCountNs;
EMBED_TABLE_LAYOUT(CliSymbolsCountNs, tree_files_count);
EMBED_TABLE_STORAGE CliSymbolsCountNs cli_symbols_count EMBED_UNUSED = {
    .tree_files_count = cli_tree_files_count,
};

typedef struct
{
    int (*tree_next_file)(const CliSymbolsAtCfg *args);
} CliSymbolsAtNs;
EMBED_TABLE_LAYOUT(CliSymbolsAtNs, tree_next_file);
EMBED_TABLE_STORAGE CliSymbolsAtNs cli_symbols_at EMBED_UNUSED = {
    .tree_next_file = cli_tree_next_file,
};

typedef struct
{
    int (*tree_walk_progress)(const CliSymbolsDoneCfg *args);
} CliSymbolsDoneNs;
EMBED_TABLE_LAYOUT(CliSymbolsDoneNs, tree_walk_progress);
EMBED_TABLE_STORAGE CliSymbolsDoneNs cli_symbols_done EMBED_UNUSED = {
    .tree_walk_progress = cli_tree_walk_progress,
};

typedef struct
{
    int (*tree_declarations_each)(const CliSymbolsQueryMaxCfg *args);
} CliSymbolsQueryMaxNs;
EMBED_TABLE_LAYOUT(CliSymbolsQueryMaxNs, tree_declarations_each);
EMBED_TABLE_STORAGE CliSymbolsQueryMaxNs cli_symbols_query_max EMBED_UNUSED = {
    .tree_declarations_each = cli_tree_declarations_each,
};

typedef struct
{
    int (*names_each)(const CliSymbolsPathEachCfg *args);
} CliSymbolsPathEachNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathEachNs, names_each);
EMBED_TABLE_STORAGE CliSymbolsPathEachNs cli_symbols_path_each EMBED_UNUSED = {
    .names_each = cli_tree_names_each,
};

typedef struct
{
    int (*signature_read)(const CliSymbolsPathTextSizeOutCfg *args);
} CliSymbolsPathTextSizeOutNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathTextSizeOutNs, signature_read);
EMBED_TABLE_STORAGE CliSymbolsPathTextSizeOutNs cli_symbols_path_text_size_out EMBED_UNUSED = {
    .signature_read = cli_symbols_signature_read,
};

typedef struct
{
    int (*slice_each)(const CliSymbolsPathCfg *args);
} CliSymbolsPathNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathNs, slice_each);
EMBED_TABLE_STORAGE CliSymbolsPathNs cli_symbols_path EMBED_UNUSED = {
    .slice_each = cli_symbols_slice_each,
};

typedef struct
{
    int (*slices_each)(const CliSymbolsPathTextSizeContextErrMsgCfg *args);
} CliSymbolsPathTextSizeContextErrMsgNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathTextSizeContextErrMsgNs, slices_each);
EMBED_TABLE_STORAGE CliSymbolsPathTextSizeContextErrMsgNs cli_symbols_path_text_size_context_err_msg EMBED_UNUSED = {
    .slices_each = cli_symbols_slices_each,
};

typedef struct
{
    int (*usages)(const CliSymbolsPathContextCfg *args);
    int (*definition)(const CliSymbolsPathContextCfg *args);
} CliSymbolsPathContextNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathContextNs, usages, definition);
EMBED_TABLE_STORAGE CliSymbolsPathContextNs cli_symbols_path_context EMBED_UNUSED = {
    .usages = cli_symbols_usages,
    .definition = cli_symbols_definition,
};

typedef struct
{
    int (*hints)(const CliSymbolsPathTextSizeContextCfg *args);
} CliSymbolsPathTextSizeContextNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathTextSizeContextNs, hints);
EMBED_TABLE_STORAGE CliSymbolsPathTextSizeContextNs cli_symbols_path_text_size_context EMBED_UNUSED = {
    .hints = cli_symbols_hints,
};

typedef struct
{
    int (*function_at)(const CliSymbolsPathContextLineCfg *args);
    int (*callers)(const CliSymbolsPathContextLineCfg *args);
    int (*callees)(const CliSymbolsPathContextLineCfg *args);
} CliSymbolsPathContextLineNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathContextLineNs, function_at, callers, callees);
EMBED_TABLE_STORAGE CliSymbolsPathContextLineNs cli_symbols_path_context_line EMBED_UNUSED = {
    .function_at = cli_symbols_function_at,
    .callers = cli_symbols_callers,
    .callees = cli_symbols_callees,
};

typedef struct
{
    int (*spans)(const CliSymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg *args);
} CliSymbolsPathTextSizeContextErrMsgFromSymbolPositionNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathTextSizeContextErrMsgFromSymbolPositionNs, spans);
EMBED_TABLE_STORAGE CliSymbolsPathTextSizeContextErrMsgFromSymbolPositionNs
    cli_symbols_path_text_size_context_err_msg_from_symbol_position EMBED_UNUSED = {
        .spans = cli_symbols_spans,
};

typedef struct
{
    int (*pair)(const CliSymbolsPathTextSizeStateCfg *args);
} CliSymbolsPathTextSizeStateNs;
EMBED_TABLE_LAYOUT(CliSymbolsPathTextSizeStateNs, pair);
EMBED_TABLE_STORAGE CliSymbolsPathTextSizeStateNs cli_symbols_path_text_size_state EMBED_UNUSED = {
    .pair = cli_symbols_pair,
};

// The outline, the declarations of the view displayed as rows (symbols_outline.c). A row is a declaration's name,
// `length` bytes, what it is, and its line counted from 0. It also gives its depth: its line's indent in steps of the
// text's smallest indent, to CLI_OUTLINE_DEEPEST. A text longer than CLI_OUTLINE_LINES_MAX lines has no rows, and the
// read stops at CLI_OUTLINE_ROWS
#define CLI_OUTLINE_DEEPEST 5u
#define CLI_OUTLINE_ROWS 4096u
#define CLI_OUTLINE_LINES_MAX 50000ULL
typedef struct
{
    char name[CLI_PATH_MAX_LEN];
    unsigned long long length;
    char type[CLI_NAME_MAX_LEN];
    unsigned long long line;
    unsigned int depth;
} CliOutlineRow;
typedef struct CliOutlineCfg CliOutlineCfg;

// The outline of the text under `key`, the file at `path`, in the language of the path, its rows in the order of their
// lines. A skeleton of reddo2d gives the rows of its tree (tree.h) at their depths in the tree. A skeleton that
// refuses keeps the rows of its last read. 1 where the call reads it anew. 0 where the outline in place is of this
// text at its serial, and it stays. 0 also where `key` is NULL or has no whole text under it, and then no outline
// stays
int cli_outline_read(const CliOutlineCfg *args);
// how many rows the outline has; and the row `at` into `row`: 1, or 0 past the last
unsigned int cli_outline_rows(const CliOutlineCfg *args);
int cli_outline_row(const CliOutlineCfg *args);
struct CliOutlineCfg
{
    const char *key;
    const char *path;
    unsigned int at;
    CliOutlineRow *row;
};

typedef struct
{
    int (*read)(const CliOutlineCfg *args);
    unsigned int (*rows)(const CliOutlineCfg *args);
    int (*row)(const CliOutlineCfg *args);
} CliOutlineNs;
EMBED_TABLE_LAYOUT(CliOutlineNs, read, rows, row);
EMBED_TABLE_STORAGE CliOutlineNs cli_outline EMBED_UNUSED = {
    .read = cli_outline_read,
    .rows = cli_outline_rows,
    .row = cli_outline_row,
};

#endif
