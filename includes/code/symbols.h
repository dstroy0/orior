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
#include "../symbols/symbols_calls.h"
#include "../callback_cfg/callback_cfg.h"
#include "../command_line/command_line_base.h"
#include "../text/edits.h"
#include "embed_dispatch_layout.h"

// one usage of a name: the tree's file it is in, by its path in the tree, and its line counted from 0. Its span from
// `from` to `to` in UTF-16 units, and its line's text, `length` bytes. Then the editor's text of the tree's file at
// `path`, with its size into `size`. The caller gives the cell back with g_platform_guard->buf_release. NULL
// where the editor has no text of the file
typedef void (*CodeUsage)(const UsageCfg *args);
typedef char *(*OpenText)(const OpenTextCfg *args);
// the usages of the name at `line`, `col` in UTF-16 units of the tree's file at `path`, each passed to `each`. The
// place's own usage goes too. Each file's text comes from `open_text`, else from the disk. For a local or a parameter,
// the usages are the leaves of its name in the function that declares it. For any other name, they are its leaves with
// the same definition in effect as the place. Where `across` is 0 they come from the file at `path` alone, else from
// every file of the tree.
//
// 1, or 0 with nothing passed on where the place names no name. 0 also where the tree knows no definition of it. -1
// with why where the cells cannot meet it (symbols_usages.c)
int symbols_usages(const SymbolsPathContextCfg *args);
// the definition in effect of the name at `line`, `col` in UTF-16 units of the tree's file at `path`, passed to `each`
// as a usage. For a local or a parameter, it is the first leaf in the function that declares it. For any other name, it
// is the leaf on the line of the define in effect, or of the first declaration the walk met. That leaf is in the
// declaration's own file. Each file's text comes from `open_text`.
//
// 1, or 0 with nothing passed on where the place names no name or the tree knows no definition of it. A define from the
// compile database has no definition here. -1 with why where the cells cannot meet it (symbols_usages.c)
int symbols_definition(const SymbolsPathContextCfg *args);
// the names that complete the word that ends at `line`, `col` in UTF-16 units of `size` bytes of `text`. The text is
// the editor's text of the tree's file at `path`. Each name goes to `each` once, with what it is and its line. First
// come the names of the file's branch in the tree, as its last walk or save joined them. Then come the names on the
// line under edit, a parameter or a local by its leaf.
//
// Each name begins with the word, and all names go where no word ends there. The call reads no text past the line under
// edit. 1, or 0 with why where the cells cannot meet the names (symbols_complete.c)
int symbols_complete(const SymbolsPathTextSizeCfg *args);
// one hint: the line and the column in UTF-16 units it comes before. Then the name of the parameter that takes the
// argument there, `length` bytes
typedef void (*Hinted)(const HintedCfg *args);
// the hints on the lines `from` to `to` of `size` bytes of `text`, the editor's text of the tree's file at `path`. At
// each call there, a hint comes before each argument. It names the parameter of the call's definition in effect that
// takes the argument. A hint needs a parameter with a name, and an argument other than that name alone. Each hint goes
// to `each` in the order of the text. 1, or 0 with why where the cells cannot meet it (symbols_hints.c)
int symbols_hints(const SymbolsPathTextSizeContextCfg *args);
// a place in a file: its line counted from 0 and its column in UTF-16 units
typedef struct
{
    unsigned int line;
    unsigned int col;
} SymbolPosition;
typedef struct
{
    void *context;
    const char *path;
    unsigned int line;
    unsigned int from;
    unsigned int to;
    const char *name;
    unsigned long long length;
    const SymbolPosition *sites;
    unsigned int count;
} CallReachedCfg;

// one function a call hierarchy reaches: the tree's file that declares it, by its path in the tree. Its name's line,
// and its span there from `from` to `to` in UTF-16 units. Its name, `length` bytes, and the places of the calls that
// lead there, `count` of them
typedef void (*CallReached)(const CallReachedCfg *args);
// the call hierarchy over the tree's files. Each file's text comes from `open_text`, else from the disk. The first call
// passes to `each` the function of the file at `path` with its name or body on line `line`, with no calls. The second
// passes each function that calls the function named on that line, with the places of its calls in its file. A call is
// a usage of the name with a bracket `(` after it.
//
// The third passes each function it calls, with the places of those calls. Each of those is the definition in effect of
// a call in its body. A function is a region that a bracket `{` opens at no depth. Its head has a bracket `(` after a
// leaf that declares its name. Each returns 1, 0 where no function is there, or -1 with why (symbols_calls.c)
int symbols_function_at(const SymbolsPathContextLineCfg *args);
int symbols_callers(const SymbolsPathContextLineCfg *args);
int symbols_callees(const SymbolsPathContextLineCfg *args);
typedef struct
{
    void *context;
    SymbolPosition from;
    SymbolPosition to;
} SpannedCfg;

// one span Expand Selection steps through, from `from` to `to`
typedef void (*Spanned)(const SpannedCfg *args);
// the spans of `size` bytes of `text`, the editor's text of the tree's file at `path`, that contain `from` to `to` and
// are more than it. Each goes to `each` once, the least first. First is the leaf the place is in. Then each bracket
// pair around it, inside its brackets and with them. Then the statement it is in among a region's, and each region with
// its head. Last is the whole text.
//
// The roles the grammar names give each span. 1, or 0 with why where the cells cannot meet them (symbols_spans.c)
int symbols_spans(const SymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg *args);
// the bracket pair at `at` in `size` bytes of `text`, the editor's text of the tree's file at `path`. The first line
// starts in its grammar's `state`. The bracket that ends at the place goes into `pair[0]`, else the bracket that starts
// there. Its other bracket goes into `pair[1]`.
//
// Each is a leaf that opens or closes by the roles its grammar names. A string's leaf or a comment's leaf is no
// bracket. The pairs are the pairs of the spans. 1, or 0 where no bracket of a pair is there. A mark of no characters
// closes no pair. 0 also where the cells cannot meet the leaves (symbols_spans.c)
int symbols_pair(const SymbolsPathTextSizeStateCfg *args);
// the roles a token's name gives it in a walk, read off its segments as for a leaf. It opens a region, or it closes
// one. It closes a bracket pair, ends a statement, or divides one. It is a bare name and has no other role. It declares
// a local, or a parameter.
//
// It ends a statement, or it is a directive's. It is an operator on memory that binds no two values, and the name after
// it comes through it. It opens a pair whose depth it counts, or it closes one. It names a thing, with any other role
// too. It is a string's or a comment's, and then it has no other role (symbols_leaves.c)
#define ROLE_REGION_OPENS 0x01u
#define ROLE_REGION_CLOSES 0x02u
#define ROLE_CLOSING 0x04u
#define ROLE_NAME 0x08u
#define ROLE_LOCAL 0x10u
#define ROLE_PARAMETER 0x20u
#define ROLE_ENDS 0x40u
#define ROLE_REACHES 0x80u
#define ROLE_DEPTH_OPENS 0x100u
#define ROLE_DEPTH_CLOSES 0x200u
#define ROLE_WORD 0x400u
#define ROLE_QUOTED 0x800u
// the roles that count the depth of a pair
#define ROLE_PAIR (ROLE_DEPTH_OPENS | ROLE_DEPTH_CLOSES)
unsigned int symbols_name_roles(const SymbolsQueryCfg *args);

struct SymbolsPathTextCfg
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

struct SymbolsPathContextCfg
{
    const char *path;
    void *context;
    unsigned int line;
    unsigned int col;
    VerbaLinea *err_msg;
    int across;
    OpenText open_text;
    void *open_text_context;
    CodeUsage each_usage;
};

struct SymbolsPathTextSizeContextCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    void *context;
    VerbaLinea *err_msg;
    unsigned int from;
    unsigned int to;
    Hinted each_hinted;
};

struct SymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    void *context;
    VerbaLinea *err_msg;
    SymbolPosition from_symbol_position;
    SymbolPosition to_symbol_position;
    Spanned each_spanned;
};

struct SymbolsPathContextLineCfg
{
    const char *path;
    void *context;
    unsigned int line;
    VerbaLinea *err_msg;
    OpenText open_text;
    void *open_text_context;
    CallReached each;
};

struct SymbolsPathTextSizeStateCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    const char *state;
    SymbolPosition at_symbol_position;
    SymbolPosition *pair;
    int *bracket_pointer; /**< Set to whether a bracket is at the position, where the caller gives one. */
};

typedef struct
{
    void (*declare)(const SymbolsPathTextSizeCfg *args);
    int (*complete)(const SymbolsPathTextSizeCfg *args);
} SymbolsPathTextSizeNs;
EMBED_TABLE_LAYOUT(SymbolsPathTextSizeNs, declare, complete);
EMBED_TABLE_STORAGE SymbolsPathTextSizeNs symbols_path_text_size EMBED_UNUSED = {
    .declare = symbols_declare,
    .complete = symbols_complete,
};

typedef struct
{
    int (*score)(const SymbolsQueryCfg *args);
    unsigned int (*name_roles)(const SymbolsQueryCfg *args);
} SymbolsQueryNs;
EMBED_TABLE_LAYOUT(SymbolsQueryNs, score, name_roles);
EMBED_TABLE_STORAGE SymbolsQueryNs symbols_query EMBED_UNUSED = {
    .score = symbols_score,
    .name_roles = symbols_name_roles,
};

typedef struct
{
    int (*tree_is_list)(const SymbolsRootCfg *args);
    void (*tree_mirror)(const SymbolsRootCfg *args);
    void (*tree_walk)(const SymbolsRootCfg *args);
    void (*tree_branches_walk)(const SymbolsRootCfg *args);
} SymbolsRootNs;
EMBED_TABLE_LAYOUT(SymbolsRootNs, tree_is_list, tree_mirror, tree_walk, tree_branches_walk);
EMBED_TABLE_STORAGE SymbolsRootNs symbols_root EMBED_UNUSED = {
    .tree_is_list = code_tree_is_list,
    .tree_mirror = code_tree_mirror,
    .tree_walk = tree_on_walk,
    .tree_branches_walk = code_tree_branches_walk,
};

typedef struct
{
    void (*tree_files_count)(const SymbolsCountCfg *args);
} SymbolsCountNs;
EMBED_TABLE_LAYOUT(SymbolsCountNs, tree_files_count);
EMBED_TABLE_STORAGE SymbolsCountNs symbols_count EMBED_UNUSED = {
    .tree_files_count = code_tree_files_count,
};

typedef struct
{
    int (*tree_next_file)(const SymbolsAtCfg *args);
} SymbolsAtNs;
EMBED_TABLE_LAYOUT(SymbolsAtNs, tree_next_file);
EMBED_TABLE_STORAGE SymbolsAtNs symbols_at EMBED_UNUSED = {
    .tree_next_file = code_tree_next_file,
};

typedef struct
{
    int (*tree_walk_progress)(const SymbolsDoneCfg *args);
} SymbolsDoneNs;
EMBED_TABLE_LAYOUT(SymbolsDoneNs, tree_walk_progress);
EMBED_TABLE_STORAGE SymbolsDoneNs symbols_done EMBED_UNUSED = {
    .tree_walk_progress = code_tree_walk_progress,
};

typedef struct
{
    int (*tree_declarations_each)(const SymbolsQueryMaxCfg *args);
} SymbolsQueryMaxNs;
EMBED_TABLE_LAYOUT(SymbolsQueryMaxNs, tree_declarations_each);
EMBED_TABLE_STORAGE SymbolsQueryMaxNs symbols_query_max EMBED_UNUSED = {
    .tree_declarations_each = code_tree_declarations_each,
};

typedef struct
{
    int (*names_each)(const SymbolsPathEachCfg *args);
} SymbolsPathEachNs;
EMBED_TABLE_LAYOUT(SymbolsPathEachNs, names_each);
EMBED_TABLE_STORAGE SymbolsPathEachNs symbols_path_each EMBED_UNUSED = {
    .names_each = tree_names_each,
};

typedef struct
{
    int (*signature_read)(const SymbolsPathTextSizeOutCfg *args);
} SymbolsPathTextSizeOutNs;
EMBED_TABLE_LAYOUT(SymbolsPathTextSizeOutNs, signature_read);
EMBED_TABLE_STORAGE SymbolsPathTextSizeOutNs symbols_path_text_size_out EMBED_UNUSED = {
    .signature_read = symbols_signature_read,
};

typedef struct
{
    int (*slice_each)(const SymbolsPathCfg *args);
} SymbolsPathNs;
EMBED_TABLE_LAYOUT(SymbolsPathNs, slice_each);
EMBED_TABLE_STORAGE SymbolsPathNs symbols_path EMBED_UNUSED = {
    .slice_each = symbols_slice_each,
};

typedef struct
{
    int (*slices_each)(const SymbolsPathTextSizeContextErrMsgCfg *args);
} SymbolsPathTextSizeContextErrMsgNs;
EMBED_TABLE_LAYOUT(SymbolsPathTextSizeContextErrMsgNs, slices_each);
EMBED_TABLE_STORAGE SymbolsPathTextSizeContextErrMsgNs symbols_path_text_size_context_err_msg EMBED_UNUSED = {
    .slices_each = symbols_slices_each,
};

typedef struct
{
    int (*usages)(const SymbolsPathContextCfg *args);
    int (*definition)(const SymbolsPathContextCfg *args);
} SymbolsPathContextNs;
EMBED_TABLE_LAYOUT(SymbolsPathContextNs, usages, definition);
EMBED_TABLE_STORAGE SymbolsPathContextNs symbols_path_context EMBED_UNUSED = {
    .usages = symbols_usages,
    .definition = symbols_definition,
};

typedef struct
{
    int (*hints)(const SymbolsPathTextSizeContextCfg *args);
} SymbolsPathTextSizeContextNs;
EMBED_TABLE_LAYOUT(SymbolsPathTextSizeContextNs, hints);
EMBED_TABLE_STORAGE SymbolsPathTextSizeContextNs symbols_path_text_size_context EMBED_UNUSED = {
    .hints = symbols_hints,
};

typedef struct
{
    int (*function_at)(const SymbolsPathContextLineCfg *args);
    int (*callers)(const SymbolsPathContextLineCfg *args);
    int (*callees)(const SymbolsPathContextLineCfg *args);
} SymbolsPathContextLineNs;
EMBED_TABLE_LAYOUT(SymbolsPathContextLineNs, function_at, callers, callees);
EMBED_TABLE_STORAGE SymbolsPathContextLineNs symbols_path_context_line EMBED_UNUSED = {
    .function_at = symbols_function_at,
    .callers = symbols_callers,
    .callees = symbols_callees,
};

typedef struct
{
    int (*spans)(const SymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg *args);
} SymbolsPathTextSizeContextErrMsgFromSymbolPositionNs;
EMBED_TABLE_LAYOUT(SymbolsPathTextSizeContextErrMsgFromSymbolPositionNs, spans);
EMBED_TABLE_STORAGE SymbolsPathTextSizeContextErrMsgFromSymbolPositionNs
    symbols_path_text_size_context_err_msg_from_symbol_position EMBED_UNUSED = {
        .spans = symbols_spans,
};

typedef struct
{
    int (*pair)(const SymbolsPathTextSizeStateCfg *args);
} SymbolsPathTextSizeStateNs;
EMBED_TABLE_LAYOUT(SymbolsPathTextSizeStateNs, pair);
EMBED_TABLE_STORAGE SymbolsPathTextSizeStateNs symbols_path_text_size_state EMBED_UNUSED = {
    .pair = symbols_pair,
};

// The outline, the declarations of the view displayed as rows (symbols_outline.c). A row is a declaration's name,
// `length` bytes, what it is, and its line counted from 0. It also gives its depth: its line's indent in steps of the
// text's smallest indent, to OUTLINE_DEEPEST. A text longer than OUTLINE_LINES_MAX lines has no rows, and the
// read stops at OUTLINE_ROWS
#define OUTLINE_DEEPEST 5u
#define OUTLINE_ROWS 4096u
#define OUTLINE_LINES_MAX 50000ULL
typedef struct
{
    char name[PATH_MAX_LEN];
    unsigned long long length;
    char type[NAME_MAX_LEN];
    unsigned long long line;
    unsigned int depth;
} CodeOutlineRow;
typedef struct OutlineCfg OutlineCfg;

// The outline of the text under `key`, the file at `path`, in the language of the path, its rows in the order of their
// lines. A skeleton of reddo2d gives the rows of its tree (tree.h) at their depths in the tree. A skeleton that
// refuses keeps the rows of its last read. 1 where the call reads it anew. 0 where the outline in place is of this
// text at its serial, and it stays. 0 also where `key` is NULL or has no whole text under it, and then no outline
// stays
int code_outline_read(const OutlineCfg *args);
// how many rows the outline has; and the row `at` into `row`: 1, or 0 past the last
unsigned int outline_rows(const OutlineCfg *args);
int outline_row(const OutlineCfg *args);
struct OutlineCfg
{
    const char *key;
    const char *path;
    unsigned int at;
    CodeOutlineRow *row;
};

typedef struct
{
    int (*read)(const OutlineCfg *args);
    unsigned int (*rows)(const OutlineCfg *args);
    int (*row)(const OutlineCfg *args);
} OutlineNs;
EMBED_TABLE_LAYOUT(OutlineNs, read, rows, row);
EMBED_TABLE_STORAGE OutlineNs code_outline EMBED_UNUSED = {
    .read = code_outline_read,
    .rows = outline_rows,
    .row = outline_row,
};

#endif
