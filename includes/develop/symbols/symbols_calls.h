// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_calls.h: the part of symbols.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef SYMBOLS_CALLS_H
#define SYMBOLS_CALLS_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/system_calls/system_calls.h"
#include "../../text/edits/edits_calls.h"
#include "embed_dispatch_layout.h"

// the most branches that the tree holds
#define BRANCHES_MAX 131072u

typedef struct SymbolsPathCfg SymbolsPathCfg;
typedef struct SymbolsPathTextCfg SymbolsPathTextCfg;
typedef struct SymbolsPathContextCfg SymbolsPathContextCfg;
typedef struct SymbolsPathTextSizeCfg SymbolsPathTextSizeCfg;
typedef struct SymbolsPathTextSizeContextCfg SymbolsPathTextSizeContextCfg;
typedef struct SymbolsPathTextSizeOutCfg SymbolsPathTextSizeOutCfg;
typedef struct SymbolsPathTextSizeContextErrMsgCfg SymbolsPathTextSizeContextErrMsgCfg;
typedef struct SymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg
    SymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg;
typedef struct SymbolsPathContextLineCfg SymbolsPathContextLineCfg;
typedef struct SymbolsPathTextSizeStateCfg SymbolsPathTextSizeStateCfg;
typedef struct SymbolsPathNameCfg SymbolsPathNameCfg;
typedef struct SymbolsQueryCfg SymbolsQueryCfg;
typedef struct SymbolsRootCfg SymbolsRootCfg;
typedef struct SymbolsQueryMaxCfg SymbolsQueryMaxCfg;
typedef struct SymbolsContextCfg SymbolsContextCfg;
typedef struct SymbolsCountCfg SymbolsCountCfg;
typedef struct SymbolsAtCfg SymbolsAtCfg;
typedef struct SymbolsDoneCfg SymbolsDoneCfg;

// one declaration found: its name, `length` bytes, what it is, and its line counted from 0
typedef void (*Declared)(const DeclaredCfg *args);

// whether the tree reads the declarations of the file at `path`: whether the tree reads the file's language
int symbols_reads(const SymbolsPathNameCfg *args);
// the declarations of `size` bytes of `text`, read in the language of the file at `path`, each passed to `each`
void symbols_declare(const SymbolsPathTextSizeCfg *args);
// How well `query` names `name`, higher the better, into `points`. The name itself ranks first, then a name it begins,
// then a name with it inside. Next comes a name whose words it starts, as `gtf` starts `go_to_file` and `goToFile`.
// Last comes a name with its characters in order. The rank ignores case, and of two names that answer alike the shorter
// comes first. 1, or 0 where it does not name it
int symbols_score(const SymbolsQueryCfg *args);
// every branch forgotten, for a tree opened in place of the last
void tree_forgotten(void);
// the tree at `root` listed, one time as it opens: every file git tracks or would track. For a tree git cannot read, it
// lists every file less `.git` and `target`. Each file is a branch under its closest parent, at max BRANCHES_MAX of
// them. A tree with a listing already keeps it. Then: whether the tree has a listing, without a new one; whether git
// gave the listing; and the time of the last listing, in milliseconds
void symbols_tree_list(const SymbolsContextCfg *args);
int code_tree_is_list(const SymbolsRootCfg *args);
int tree_git(void);
unsigned long long tree_listing_at(void);
// the files of the tree's listing: how many, and the bytes of their paths with their ends. Then the next file at or
// past `*at`, from 0: its path into `path`, sized for PATH_MAX_LEN, and `*at` moved past it. 1, or 0 past the last.
// Then whether a branch of the listed tree is at `path`, for a file and for a folder
void code_tree_files_count(const SymbolsCountCfg *args);
int code_tree_next_file(const SymbolsAtCfg *args);
int symbols_tree_has_file(const SymbolsPathNameCfg *args);
int symbols_tree_has_folder(const SymbolsPathNameCfg *args);
// a change the tree tells of: its path from the tree's top, and its type, a CHANGE_ number
typedef void (*TreeChange)(const EachPathTypeCfg *args);
// what the trunk keeps now at each of `paths`, `count` of them, mirrored to its closest parent. A file git does not
// ignore joins, and the walk reads that file and not the tree. A folder's own files join. A path with nothing there
// goes, and then each folder with nothing under it goes in turn
void code_tree_mirror(const SymbolsRootCfg *args);
// the tree at `root` listed again, as a listing's rules change or the watch loses changes. Each file in the new listing
// joins, and each file out of it goes. Each goes to `emit` where the caller gives one, and no other branch changes
void symbols_tree_relist(const SymbolsContextCfg *args);
// each file of the tree stamped where nothing reports its changes, each stamp that moved passed to `emit`
void symbols_tree_stamp(const SymbolsContextCfg *args);
// the tree's branches walked on a thread of its own, one time as it opens, and again only over a mount added or taken
void tree_on_walk(const SymbolsRootCfg *args);
// the branches `paths`, `count` of them, each of a file that changed, walked in this call
void code_tree_branches_walk(const SymbolsRootCfg *args);
// the progress of the first read of the tree's files, `done` of `total`: 1 while the read runs, else 0
int code_tree_walk_progress(const SymbolsDoneCfg *args);
// the read that runs stopped, with what it read kept
void tree_walk_stop(void);
// whether the first read of the tree's files still runs
int tree_unwalked(void);
// whether the first read of the tree's files still runs after a wait of no more than `milliseconds` for its end
int tree_unwalked_within(unsigned long long milliseconds);
// One declaration a query finds, passed to a caller with its `context`. It gives its name, `name_length` bytes, and
// what it is. It gives its file's tree path and its own line of text, `text_length` bytes. A zero ends each text, and
// the line counts from 0. The texts are the search's own for the one call
typedef struct
{
    void *context;
    const char *name;
    unsigned long long name_length;
    const char *type;
    const char *path;
    const char *text;
    unsigned long long text_length;
    unsigned int line;
} EachFoundCfg;
// the declarations whose names answer `query`, at max `max` of them, each passed to `each` with `context`, the best
// first. 1 where the first read of the tree still runs, else 0 (symbols.c)
int code_tree_declarations_each(const SymbolsQueryMaxCfg *args);
// The names the tree holds for the file at `path`, as its last walk or save joined the file's branch. Each name goes to
// `each` with `context`. The read copies the branch's cell once and walks no text. Returns 1, or 0 where the tree holds
// no branch at `path` or the cells cannot meet the copy (symbols.c)
typedef struct
{
    const char *path;
    void (*each)(const EachTextLengthCfg *args);
    void *context;
} SymbolsPathEachCfg;
int tree_names_each(const SymbolsPathEachCfg *args);
// the signature of the call the cursor is in at `line`, `col` in UTF-16 units of `size` bytes of `text`. The text is
// the lines the page passes from the file at `path`, and the first starts in its grammar's `state`. The call writes
// `{"name", "active", "arguments": [{"text", "type"}], "declarations": [{"path", "line", "label", "params":
// [[from, to]], "types", "count", "variadic", "differs"}], "reading"}`.
//
// The declarations are every declaration of the call's name in the tree, in order of fit. The call writes `null` where
// the cursor is in no call. It also writes
// `null` where the tree does not read the file's language. 1, or 0 with why where the cells cannot meet it.
//
// The call also writes the first declaration that fits the call into `store` as a panel. The panel marks the call's
// parameter and the parameters the arguments differ from. 1, or 0 with why where the cursor is in no call. It also
// gives 0 where the tree knows no declaration or the cells cannot meet the read (symbols.c)
int symbols_signature_read(const SymbolsPathTextSizeOutCfg *args);
// the line of no branch, for a bracket the slice closes. Then the call that takes each line of a slice: the path of the
// branch it came from, or EMBED_NULL. Its line there, or SLICE_NOWHERE, and its text, `length` bytes. Last, the same
// slice passed to `each` a line at a time, in place of a write (symbols_slice.c)
#define SLICE_NOWHERE 0xffffffffu
typedef void (*SliceLine)(const SliceLineCfg *args);
int symbols_slice_each(const SymbolsPathCfg *args);
// the call that takes each window of a branch's slices after the slice's lines. It gets the window's first and last
// lines. It also gets the lines that open the regions around the first, outermost first, and their count. It returns 1
// to cut the next window, 0 to stop.
//
// Then the branch at `path`, `size` bytes of `text`, cut in one walk into the slices of its windows. Each window is
// `height` lines, from the branch's first line. The walk cuts each window with a leaf as it reaches it. The brackets of
// the active lines above the window give its openers. Its slice goes to `each` a line at a time, then to `window`. 1,
// or 0 with why where the cells cannot meet the walk (symbols_slice.c)
typedef int (*SliceWindow)(const SliceWindowCfg *args);
int symbols_slices_each(const SymbolsPathTextSizeContextErrMsgCfg *args);

struct SymbolsPathCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    void *context;
    VerbaLinea *err_msg;
    unsigned int first;
    unsigned int last;
    const unsigned int *opener;
    unsigned int openers;
    SliceLine each_slice_line;
};

struct SymbolsPathTextSizeCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    Declared each_declared;
    void *context;
    unsigned int line;
    unsigned int col;
    VerbaLinea *err_msg;
};

struct SymbolsPathTextSizeOutCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    const CellOwner *owner;
    const char *state;
    unsigned int line;
    unsigned int col;
    VerbaLinea *err_msg;
    SignatureStore *store;
};

struct SymbolsPathTextSizeContextErrMsgCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    void *context;
    VerbaLinea *err_msg;
    SliceLine each_slice_line;
    unsigned int height;
    SliceWindow window;
};

struct SymbolsPathNameCfg
{
    const char *path;
    const char *name;
    VerbaLinea *out;
    unsigned int line;
    VerbaLinea *err_msg;
};

struct SymbolsQueryCfg
{
    const char *query;
    const char *name;
    unsigned long long name_length;
    long long *points;
};

struct SymbolsRootCfg
{
    const char *root;
    const char *const *paths;
    unsigned int count;
};

struct SymbolsQueryMaxCfg
{
    const char *query;
    unsigned int max;
    void (*each)(const EachFoundCfg *args);
    void *context;
};

struct SymbolsContextCfg
{
    void *context;
    const char *root;
    TreeChange emit;
};

struct SymbolsCountCfg
{
    unsigned int *count_pointer;
    unsigned long long *bytes;
};

struct SymbolsAtCfg
{
    unsigned int *at;
    char *path_out;
};

struct SymbolsDoneCfg
{
    unsigned long long *done;
    unsigned long long *total;
};

typedef struct
{
    int (*reads)(const SymbolsPathNameCfg *args);
    int (*tree_has_file)(const SymbolsPathNameCfg *args);
    int (*tree_has_folder)(const SymbolsPathNameCfg *args);
} SymbolsPathNameNs;
EMBED_TABLE_LAYOUT(SymbolsPathNameNs, reads, tree_has_file, tree_has_folder);
EMBED_TABLE_STORAGE SymbolsPathNameNs symbols_path_name EMBED_UNUSED = {
    .reads = symbols_reads,
    .tree_has_file = symbols_tree_has_file,
    .tree_has_folder = symbols_tree_has_folder,
};

typedef struct
{
    void (*tree_list)(const SymbolsContextCfg *args);
    void (*tree_relist)(const SymbolsContextCfg *args);
    void (*tree_stamp)(const SymbolsContextCfg *args);
} SymbolsContextNs;
EMBED_TABLE_LAYOUT(SymbolsContextNs, tree_list, tree_relist, tree_stamp);
EMBED_TABLE_STORAGE SymbolsContextNs symbols_context EMBED_UNUSED = {
    .tree_list = symbols_tree_list,
    .tree_relist = symbols_tree_relist,
    .tree_stamp = symbols_tree_stamp,
};

#endif
