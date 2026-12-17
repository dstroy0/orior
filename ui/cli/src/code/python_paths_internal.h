// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// python_paths_internal.h: what the Python paths sources share. The record of one read holds the expressions of one
// script, their texts, and the values that they may be
#ifndef PYTHON_PATHS_INTERNAL_H
#define PYTHON_PATHS_INTERNAL_H
#include "../../../../includes/pool/pool.h"
#include "embed_dispatch_layout.h"
#include "python_paths.h"

typedef struct CliPythonPathsTextTextMaxCtx CliPythonPathsTextTextMaxCtx;
typedef struct CliPythonPathsSizeCtx CliPythonPathsSizeCtx;
typedef struct CliPythonPathsExprCtx CliPythonPathsExprCtx;
typedef struct CliPythonPathsOutCtx CliPythonPathsOutCtx;
typedef struct CliPythonPathsTextCtx CliPythonPathsTextCtx;
typedef struct CliPythonPathsCtx CliPythonPathsCtx;
typedef struct CliPythonPathsAtCtx CliPythonPathsAtCtx;
typedef struct CliPythonPathsTextTypeCtx CliPythonPathsTextTypeCtx;
typedef struct CliPythonPathsFirstCtx CliPythonPathsFirstCtx;

// the max expressions, list items, characters of one expression, bytes of texts, values and names of the read of one
// script. Also no expression, and the max values of two lists in pairs. The read of a script takes room for its script,
// within these maxima
#define CLI_PY_EXPRS 16384u
#define CLI_PY_ITEMS 16384u
#define CLI_PY_CHARACTERS (1u << 20u)
#define CLI_PY_TEXT (1u << 22u)
#define CLI_PY_VALUES 65536u
#define CLI_PY_NAMES 1024u
#define CLI_PY_NONE 0xffffffffu
#define CLI_PY_PAIRS 256u

// the types of an expression: a name, a string, a whole number, a call, an attribute and an index. Also two that `/`
// joins, two that `+` adds, and a tuple or a list
enum
{
    CLI_EXPR_NAME,
    CLI_EXPR_TEXT,
    CLI_EXPR_NUMBER,
    CLI_EXPR_CALL,
    CLI_EXPR_ATTR,
    CLI_EXPR_INDEX,
    CLI_EXPR_JOIN,
    CLI_EXPR_ADD,
    CLI_EXPR_MANY
};

// An expression: its type, its name or string in the texts, and its number. Then the expression it is of, or the left
// of two, and the index, or the right of two. Then `count` arguments or items, from `first` in the items
typedef struct
{
    unsigned int type;
    unsigned int text;
    long long number;
    unsigned int left;
    unsigned int right;
    unsigned int first;
    unsigned int count;
} CliExpr;

// What an expression may be: `count` texts, their places in the texts listed from `first` in the values
typedef struct
{
    unsigned int first;
    unsigned int count;
} CliValues;

// A name the script set, its place in the texts, and what it may be
typedef struct
{
    unsigned int name;
    CliValues values;
} CliPyName;

// The logical lines of one script: their text, the bytes of it in use and its capacity. Then the start and the length
// of each line, `count` of them, `lines_max` at most
typedef struct
{
    char *text;
    unsigned int used;
    unsigned int text_max;
    unsigned int *start;
    unsigned int *length;
    unsigned int count;
    unsigned int lines_max;
} CliPyLines;

// The read of one script: its expressions, the items of their lists and of the lists that the read has open. Also the
// characters of the expression at hand and the place of the read, the texts, the values, and the lists that the read
// joins. Also the names that the script sets, its path, and what it puts on `sys.path`, as places in the texts. One
// cell for the script holds its lists, each with room for it, and `read_state` names the cell. It holds `exprs_max`
// expressions and `items_max` items, stacked items and ranges, `characters_max` characters, and `text_max` bytes of
// texts. It also holds CLI_PY_VALUES values and found
typedef struct CliPy
{
    CliExpr *expr;
    unsigned int exprs;
    unsigned int exprs_max;
    unsigned int *item;
    unsigned int items;
    unsigned int items_max;
    unsigned int *stack;
    unsigned int stacked;
    unsigned int *character;
    unsigned int characters;
    unsigned int characters_max;
    unsigned int at;
    char *text;
    unsigned int used;
    unsigned int text_max;
    unsigned int *value;
    unsigned int values;
    CliValues *range;
    unsigned int ranged;
    CliPyName name[CLI_PY_NAMES];
    unsigned int names;
    char file[CLI_PATH_MAX_LEN];
    unsigned int *found;
    unsigned int founds;
    unsigned char *read_state;
    CliPyLines lines;
} CliPy;

// a new, empty read of a script of `size` bytes, in a cell with room for it, and the read before it given back. 1, or
// 0 where the pool refuses the cell and the read holds nothing. Also the cell of the read, given back once the caller
// has what it found (python_paths.c)
int cli_py_read_state_alloc(const CliPythonPathsSizeCtx *args);
void cli_py_read_state_free(CliPy *py);
// the logical lines of a script, in the cell of the read: `text_max` bytes of their text at `text`. Also the start
// and length of `lines_max` lines at `start` and `length`, before the read of any (python_paths.c)
void cli_py_lines_position(const CliPythonPathsTextTextMaxCtx *args);

// `length` bytes of `text` in the texts, with a 0 after them: their place, or CLI_PY_NONE where they do not fit. The
// text at a place. The expression that the whole of `length` bytes of `text` writes: its place, or CLI_PY_NONE where
// the read takes no such expression (python_paths_parse.c)
unsigned int cli_py_text_append(const CliPythonPathsTextCtx *args);
const char *cli_py_text(const CliPythonPathsAtCtx *args);
unsigned int cli_py_parse(const CliPythonPathsTextCtx *args);

// a text after the values, and the values from `first` to the end as a list. The dotted name, such as `os.path.join`,
// that an expression of names and attributes writes into `out`: 1, or 0 where it writes none. What an expression may
// be, by the names that the script sets. The folders in a folder, each a value of a loop over its entries. The folders
// above a path, the path first, up to the top of its drive (python_paths_eval.c)
void cli_py_value_append(const CliPythonPathsTextTypeCtx *args);
CliValues cli_py_values_from(const CliPythonPathsFirstCtx *args);
int cli_py_dot(const CliPythonPathsExprCtx *args);
CliValues cli_py_eval(const CliPythonPathsExprCtx *args);
CliValues cli_py_folders_in(const CliPythonPathsCtx *args);
CliValues cli_py_upward(const CliPythonPathsOutCtx *args);
// the folder that contains `path`, as `os.path.dirname` gives it, written into `out` (python_paths_eval.c)
void cli_py_parent(const CliPythonPathsOutCtx *args);

// what the script at `file`, `size` bytes of `text`, puts on `sys.path`, in each form that it may write them, in the
// found. The call takes a read for it, and buf_release gives it back once the caller has the found. The pool may
// refuse its cell, and then the call finds none (python_paths.c)
void cli_py_paths_in(const CliPythonPathsSizeCtx *args);

struct CliPythonPathsTextTextMaxCtx
{
    char *text_out;
    unsigned int text_max;
    unsigned int *start;
    unsigned int *length_u32s;
    unsigned int lines_max;
    CliPy *py;
};

struct CliPythonPathsSizeCtx
{
    unsigned long long size;
    const char *text;
    const char *file;
    CliPy *py;
};

struct CliPythonPathsExprCtx
{
    unsigned int expr;
    VerbaLinea *out;
    CliPy *py;
};

struct CliPythonPathsOutCtx
{
    VerbaLinea *out;
    const char *path;
    CliPy *py;
};

struct CliPythonPathsTextCtx
{
    const char *text;
    unsigned long long length;
    CliPy *py;
};

struct CliPythonPathsCtx
{
    const char *folder;
    CliPy *py;
};

struct CliPythonPathsAtCtx
{
    unsigned int at;
    CliPy *py;
};

struct CliPythonPathsTextTypeCtx
{
    unsigned int text_u32;
    CliPy *py;
};

struct CliPythonPathsFirstCtx
{
    unsigned int first;
    CliPy *py;
};

typedef struct
{
    int (*py_read_state_alloc)(const CliPythonPathsSizeCtx *args);
    void (*py_paths_in)(const CliPythonPathsSizeCtx *args);
} CliPythonPathsSizeNs;
EMBED_TABLE_LAYOUT(CliPythonPathsSizeNs, py_read_state_alloc, py_paths_in);
EMBED_TABLE_STORAGE CliPythonPathsSizeNs cli_python_paths_size_internal EMBED_UNUSED = {
    .py_read_state_alloc = cli_py_read_state_alloc,
    .py_paths_in = cli_py_paths_in,
};

typedef struct
{
    void (*py_lines_position)(const CliPythonPathsTextTextMaxCtx *args);
} CliPythonPathsTextTextMaxNs;
EMBED_TABLE_LAYOUT(CliPythonPathsTextTextMaxNs, py_lines_position);
EMBED_TABLE_STORAGE CliPythonPathsTextTextMaxNs cli_python_paths_text_text_max_internal EMBED_UNUSED = {
    .py_lines_position = cli_py_lines_position,
};

typedef struct
{
    unsigned int (*py_text_append)(const CliPythonPathsTextCtx *args);
    unsigned int (*py_parse)(const CliPythonPathsTextCtx *args);
} CliPythonPathsTextNs;
EMBED_TABLE_LAYOUT(CliPythonPathsTextNs, py_text_append, py_parse);
EMBED_TABLE_STORAGE CliPythonPathsTextNs cli_python_paths_text_internal EMBED_UNUSED = {
    .py_text_append = cli_py_text_append,
    .py_parse = cli_py_parse,
};

typedef struct
{
    const char *(*py_text)(const CliPythonPathsAtCtx *args);
} CliPythonPathsAtNs;
EMBED_TABLE_LAYOUT(CliPythonPathsAtNs, py_text);
EMBED_TABLE_STORAGE CliPythonPathsAtNs cli_python_paths_at_internal EMBED_UNUSED = {
    .py_text = cli_py_text,
};

typedef struct
{
    void (*py_value_append)(const CliPythonPathsTextTypeCtx *args);
} CliPythonPathsTextTypeNs;
EMBED_TABLE_LAYOUT(CliPythonPathsTextTypeNs, py_value_append);
EMBED_TABLE_STORAGE CliPythonPathsTextTypeNs cli_python_paths_text_type_internal EMBED_UNUSED = {
    .py_value_append = cli_py_value_append,
};

typedef struct
{
    CliValues (*py_values_from)(const CliPythonPathsFirstCtx *args);
} CliPythonPathsFirstNs;
EMBED_TABLE_LAYOUT(CliPythonPathsFirstNs, py_values_from);
EMBED_TABLE_STORAGE CliPythonPathsFirstNs cli_python_paths_first_internal EMBED_UNUSED = {
    .py_values_from = cli_py_values_from,
};

typedef struct
{
    int (*py_dot)(const CliPythonPathsExprCtx *args);
    CliValues (*py_eval)(const CliPythonPathsExprCtx *args);
} CliPythonPathsExprNs;
EMBED_TABLE_LAYOUT(CliPythonPathsExprNs, py_dot, py_eval);
EMBED_TABLE_STORAGE CliPythonPathsExprNs cli_python_paths_expr_internal EMBED_UNUSED = {
    .py_dot = cli_py_dot,
    .py_eval = cli_py_eval,
};

typedef struct
{
    CliValues (*py_folders_in)(const CliPythonPathsCtx *args);
} CliPythonPathsNsTable;
EMBED_TABLE_LAYOUT(CliPythonPathsNsTable, py_folders_in);
EMBED_TABLE_STORAGE CliPythonPathsNsTable cli_python_paths_internal EMBED_UNUSED = {
    .py_folders_in = cli_py_folders_in,
};

typedef struct
{
    CliValues (*py_upward)(const CliPythonPathsOutCtx *args);
    void (*py_parent)(const CliPythonPathsOutCtx *args);
} CliPythonPathsOutNs;
EMBED_TABLE_LAYOUT(CliPythonPathsOutNs, py_upward, py_parent);
EMBED_TABLE_STORAGE CliPythonPathsOutNs cli_python_paths_out_internal EMBED_UNUSED = {
    .py_upward = cli_py_upward,
    .py_parent = cli_py_parent,
};

#endif
