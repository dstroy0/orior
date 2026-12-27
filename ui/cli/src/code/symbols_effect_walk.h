// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_effect_walk.h: the calls of symbols.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in symbols.c.
#ifndef CODE_SYMBOLS_EFFECT_WALK_H
#define CODE_SYMBOLS_EFFECT_WALK_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/sift.h"
#include "../../../../includes/text/text.h"
#include "../builds/compile_db.h"
#include "../editor/files.h"
#include "embed_dispatch_layout.h"
#include "symbols_calls.h"
#include "symbols_effect.h"
#include "symbols_find.h"
#include "symbols_hints.h"
#include "symbols_internal.h"
#include "symbols_tree.h"
#include "symbols_usages.h"

// the max types of declaration of one file whose texts the code reads once and shares among its declarations
#define CLI_SYMBOLS_TYPES 16u

// The storage that a walk goes through: one file's declarations as read, before the code stores them. That is their
// names and types and the declarations, each in a cell at their max, how many and their bytes. Also the place of each
// type read among those texts. Also the one cell that the code reads each file into, of the max that a file read holds
// and the slack. Also the folders and files mounted beside the tree when it started, each with its name and its whole
// path, and how many
typedef struct
{
    char *read_text;
    unsigned int text_capacity;
    CliDeclaration *read_symbols;
    unsigned int symbol_capacity;
    unsigned int read_count;
    unsigned int read_used;
    unsigned int type[CLI_SYMBOLS_TYPES];
    unsigned int types;
    unsigned char *file_bytes;
    const char **mount_name;
    const char **mount_path;
    unsigned int mounts;
} CliTreeWalk;

// the code does not walk a file larger than this for its declarations
#define CLI_SYMBOLS_LARGEST (1u << 20u)

// One condition open: whether its region is active, whether the walk took one of its arms, and whether the region it
// opens in is active
typedef struct
{
    int active;
    int reserved;
    int outer;
} CliEffectCondition;

// One declaration that the leaves of a branch name, in a slice's walk. That is its line, the name it declares and its
// type, places among the walk's texts, and the name's length
typedef struct
{
    unsigned int line;
    unsigned int name;
    unsigned int length;
    unsigned int type;
} CliEffectDeclared;

// A branch that the walk is in: its leaves, and its open conditions and how many. Also the lines of the declarations of
// the name sought in it, and how many. For a slice's walk, each declaration of its leaves, as the code reads them, in a
// cell at their max, how many and the capacity. Also its place among the branches read whole
typedef struct
{
    CliLeafRead read;
    CliEffectCondition condition[CLI_EFFECT_DEPTH];
    unsigned int open;
    unsigned int needle[CLI_EFFECT_NEEDLE];
    unsigned int needles;
    CliEffectDeclared *declared;
    unsigned int declareds;
    unsigned int declared_capacity;
    unsigned int read_at;
} CliEffectBranch;

// A macro that the walk met: its name and its value's text, each a text and its length. Also its value's leaves, those
// of `read` from `first` to before `end`. Also whether it takes arguments like a call. If so, its parameters' names,
// each a text and its length, how many, and whether it takes the arguments past them. Also the branch that the walk met
// it in, a place among the walk's texts, its line, and whether it met it at an undefine. Also its directive among what
// a slice's walk met
typedef struct
{
    unsigned int seen;
    const char *name;
    unsigned long long name_length;
    const char *value;
    unsigned long long value_length;
    const CliLeafRead *read;
    unsigned int first;
    unsigned int end;
    int called;
    const char *param[CLI_DEFINE_PARAMS];
    unsigned long long param_length[CLI_DEFINE_PARAMS];
    unsigned int params;
    int rest;
    unsigned int path;
    unsigned int line;
    int undefined;
} CliEffectMet;

// A branch a slice's walk reads: the walk and the branch
typedef struct
{
    CliEffect *effect;
    CliEffectBranch *branch;
} CliEffectDeclaring;

typedef struct
{
    CliEffect *effect;
    const CliEffectSeen *seen;
    const CliLeafRead *read;
    unsigned int leaf;
    const CliEffectMet *met;
    const CliEffect *effect_read;
    const char *whole;
    char *out;
    const char *path;
    const char *folder;
    unsigned long long folder_length;
    const char *named;
    unsigned long long length;
    int angled;
    unsigned int upto;
    unsigned int depth;
    CliEffectBranch *branch;
    unsigned int role;
    unsigned int from;
    unsigned int to;
    unsigned int path_u32;
    unsigned int read_at;
    unsigned int named_u32;
    unsigned int end;
    const unsigned char *bytes;
    unsigned long long size;
    int from_disk;
    unsigned int first;
    unsigned int *declared_at;
} SymbolsEffectCtx;

// One call of cli_effect_tree_file as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsEffectCtx *args;
    int result;
} CliTreeJobEffectTreeFile;

// A declaration read: its name, and its type's text where the file's declarations have not read it before, after the
// name with its NUL
void cli_leaf_declare(const DeclaredCfg *args);

// what a slice's walk met, put in the walk's cell after what it met before. Returns its place among them. Else
// JSON_NONE where the walk is no slice's, or where the cells cannot meet it and refuse the walk
unsigned int cli_effect_visit(const SymbolsEffectCtx *args);

// the job of cli_effect_tree_file, run by the thread that holds the claim of the tree
void cli_effect_tree_file_job(void *context);

// whether the walk walked the branch at `path` already. Where it did not, the code puts it among those walked
int cli_effect_on_walk(const SymbolsEffectCtx *args);

// a declaration that the leaves of a branch name, when a slice's walk or a walk that notes reads the leaves. A branch's
// own text, the editor's or one that the tree did not read yet, declares what its leaves name. For a walk that notes,
// its line goes among those of the name sought. For a slice's walk, it goes after those before it
void cli_effect_declaring(const DeclaredCfg *args);

// the leaf after the last of the directive whose role is the leaf `role`. That is the end of its line, and of each next
// line while the line before it ends with a leaf that its grammar names `continued`
unsigned int cli_effect_directive_end(const SymbolsEffectCtx *args);

// the first leaf from `from` to before `to` none of whose blank or comment it is, `to` where all are
unsigned int cli_effect_next(const SymbolsEffectCtx *args);

// the define or undefine whose role is the leaf `role` and whose name is the leaf `named`. Its leaves go from its
// line's first, `from`, to before `end`. The walk met it in the branch at `path`, a place among the texts, `read_at`
// among the branches that a slice's walk read whole
//
// Where the leaf right after the name is a parameter's leaf but no name, the macro takes arguments like a call. That
// leaf opens its parameters, and the next such leaf closes them. Each leaf between them that its grammar names a
// parameter and a name is one parameter. A leaf named `rest` among them takes the arguments past them. Its value is the
// leaves after, and its text is the define's from the leaf after its name, without white space at either end
void cli_effect_define(const SymbolsEffectCtx *args);

// the condition that the directive whose role is the leaf `role` opens, put last among those of the branch. The
// condition asks whether the name `named`, `length` bytes, has a definition, or whether its leaves to before `end` give
// a value that is not 0
void cli_effect_condition_open(const SymbolsEffectCtx *args);

// the branch's last open condition turned or closed by the directive whose role is the leaf `role`: 1, or 0 where the
// directive does neither
int cli_effect_condition_turn(const SymbolsEffectCtx *args);

// a branch that a slice's walk read whole, its bytes and its leaves, put in the walk's cell after those read before.
// Returns its place among them, or JSON_NONE, with the walk refused, where the cells cannot meet it
unsigned int cli_effect_branch_read_append(const SymbolsEffectCtx *args);

// each leaf from `first` to before `end` of the branch that the walk starts from that names the name sought, neither a
// comment's nor a string's. The code passes it on with the definition of the name in effect there, as a usage knows it.
// That is the define in effect, else the first declaration of it that the walk met, else none
void cli_effect_noted_line(const SymbolsEffectCtx *args);

// the line of the branch's leaf `from`, which is no directive's, read. In an active region, the walk meets each
// declaration on it. Whatever the region, `declared_at` moves past them. The code puts the line among the walk's texts
// for each needle that names it
void cli_effect_line_met(const SymbolsEffectCtx *args);

#endif
