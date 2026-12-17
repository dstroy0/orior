// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// files_calls.h: the part of files.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef FILES_CALLS_H
#define FILES_CALLS_H
#include "../callback_cfg/callback_cfg.h"
#include "../system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

typedef struct CliFilesContextCfg CliFilesContextCfg;
typedef struct CliFilesPasteCfg CliFilesPasteCfg;
typedef struct CliFilesCountCfg CliFilesCountCfg;
typedef struct CliFilesRootCfg CliFilesRootCfg;
typedef struct CliFilesCountOutCfg CliFilesCountOutCfg;
typedef struct CliFilesRootCountCfg CliFilesRootCountCfg;
typedef struct CliFilesRootRowsCfg CliFilesRootRowsCfg;
typedef struct CliFilesRankedAtCfg CliFilesRankedAtCfg;
typedef struct CliFilesRootPathCfg CliFilesRootPathCfg;
typedef struct CliFilesQueryCfg CliFilesQueryCfg;
typedef struct CliFilesRootOutErrMsgCfg CliFilesRootOutErrMsgCfg;
typedef struct CliFilesRootEachCfg CliFilesRootEachCfg;
typedef struct CliFilesRootErrMsgCfg CliFilesRootErrMsgCfg;
typedef struct CliFilesRootErrMsgTextCfg CliFilesRootErrMsgTextCfg;
typedef struct CliFilesRootPathsCfg CliFilesRootPathsCfg;
typedef struct CliFilesTextCfg CliFilesTextCfg;
typedef struct CliFilesRootOutDirCfg CliFilesRootOutDirCfg;
typedef struct CliFilesRootEachContextCfg CliFilesRootEachContextCfg;
typedef struct CliFilesPathCfg CliFilesPathCfg;
typedef struct CliFilesPathErrMsgCfg CliFilesPathErrMsgCfg;
typedef struct CliFilesQueryLettersCfg CliFilesQueryLettersCfg;
typedef struct CliFilesCfg CliFilesCfg;
typedef struct CliFilesViewCfg CliFilesViewCfg;
typedef struct CliFilesPathTypeCfg CliFilesPathTypeCfg;
typedef struct CliFilesGitCfg CliFilesGitCfg;

// A list of paths. It holds where each path starts in the text, a 0 after each, `count` of them in capacity for
// `max`. It holds the bytes the text uses, in capacity for `text_max`. Its starts and text are cells of the cellblock,
// counted to the files, taken at the sizes the make knows
typedef struct
{
    unsigned int *start;
    unsigned int count;
    unsigned int max;
    char *text;
    unsigned long long used;
    unsigned long long text_max;
} CliFiles;

// A sorted list of paths in one movable cell of the files module. Each path's place from `text_at` comes first, as
// many as `count`, and the paths follow, a 0 after each. A reader reads a path into a buffer of its own call
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned int count;
    unsigned long long text_at;
} CliPicked;

// What a view of the tree's files passes to its callback: `context`, and the files in the files module's movable
// cell, valid for the call alone
typedef struct
{
    void *context;
    const CliPicked *files;
} CliFilesEachCfg;

// Every file of the tree at `root`, at max CLI_FILES_MAX of them, sorted, in a movable cell of the files module. The
// files go to `each` with `context`, and the module gives the cell back before it returns. Returns 1, or 0 where the
// cellblock cannot meet the view and the files do not go to `each` (files_seen.c)
int cli_files_each(const CliFilesRootPathsCfg *args);
// The path at `index` of the view `view` read into `path_out`, CLI_PATH_MAX_LEN bytes: `path_out`, empty past the
// view. Whether `path` is among the files of the view (files_cells.c)
const char *cli_files_view_at(const CliFilesViewCfg *args);
int cli_files_view_contains(const CliFilesViewCfg *args);
// The files of the folder at `root`, less `.git` and `target`, walked from its top. Each file's path from the top
// goes to `each`, at max CLI_FILES_MAX of them (files_seen.c)
void cli_files_walk(const CliFilesRootEachContextCfg *args);
// Each path the tree lists off its trunk passed to `each`, git's where git reads the tree, its word into `*git`.
// Returns 1 where the listing is whole. A folder's list alone works the same way. Then whether a path runs through a
// folder a walk does not go into, `git` naming whether git decides the rest. Last, which of `paths`, `count` of them,
// git ignores, 1 into `ignored` for each (files_seen.c)
int cli_files_on_list(const CliFilesRootEachContextCfg *args);
int cli_files_folder_list(const CliFilesRootEachCfg *args);
int cli_files_path_skip(const CliFilesGitCfg *args);
void cli_files_ignored_read(const CliFilesRootPathsCfg *args);
// The name of every file of the tree, and every ending, `.lean` from a name's last dot, each once, sorted. The view
// goes to `each` as cli_files_each passes its files, and returns as it returns (files_seen.c)
int cli_files_types_each(const CliFilesRootPathsCfg *args);
// The files' own report, `<pool's bytes> <their mark> 0`, written into `out`. The mark is the max of the cellblock
// the views and lists occupied at once. Then the path at `index`, and whether `path` is among the files, which are in
// order (files_cells.c)
void cli_files_cells_usage_write(const CliFilesRootOutDirCfg *args);
const char *cli_files_at(const CliFilesCfg *args);
int cli_files_contains(const CliFilesPathTypeCfg *args);
// the place of `path` among the sorted files, their count where it is not among them
unsigned int cli_files_index(const CliFilesPathTypeCfg *args);
// The tree listed behind the window, as a tree opens. Then whether git tracks the path or would. It does for a file
// it lists, and for a file in a folder that holds one it lists or at the tree's top. It does too for a file in a
// folder the tree does not hold, as one just made, that git does not ignore. In a tree git cannot read, it does for
// every path (files_seen.c, files_tracked.c)
void cli_files_warm(const CliFilesRootPathsCfg *args);
int cli_files_track(const CliFilesRootPathCfg *args);

// Each of `from`, a file or a folder and all it contains, copied or moved into the folder `into` of the tree. A name
// the folder holds already takes a number, `notes (2).txt` and on, and the pairs go out as `[{"from", "to"}]`. Then
// the same copy as a paste makes, with a report for each file as it copies. Then the tree's path for `name` in `into`,
// with a number where it holds it already.
//
// Then `size` bytes of `data` written at `at` of the file at the tree's `path` as it comes a part at a time. The last
// part moves it over the file. Last, each of `from`, on this machine, copied into `into` of a tree on another machine
// through `call`. Each returns 1, or 0 with why given (files_paste.c)
int cli_files_paste(const CliFilesPasteCfg *args);
int cli_files_free_in(const CliFilesRootErrMsgCfg *args);
int cli_files_write_part(const CliFilesRootPathCfg *args);

// A paste: the tree at `root`, the folder `into` under it, the `count` paths of `from` under it, and whether they move.
// The pairs go into `out`, and why it failed into `err_msg`
struct CliFilesPasteCfg
{
    const char *root;
    const char *into;
    const char *const *from;
    unsigned int count;
    int moving;
    VerbaLinea *out;
    VerbaLinea *err_msg;
};

struct CliFilesRootPathCfg
{
    const char *root;
    const char *path;
    VerbaLinea *err_msg;
    unsigned long long at;
    const void *data;
    unsigned long long size;
    int last;
};

struct CliFilesRootEachCfg
{
    const char *root;
    void (*each)(const CliEachPathLengthCfg *args);
    void *context;
    const char *folder;
    int git;
};

struct CliFilesRootErrMsgCfg
{
    const char *root;
    VerbaLinea *err_msg;
    const char *into;
    const char *name;
    char *path_out;
};

struct CliFilesRootPathsCfg
{
    const char *root;
    const char *const *paths;
    unsigned int count;
    unsigned char *ignored;
    void (*each)(const CliFilesEachCfg *args);
    void *context;
};

struct CliFilesRootOutDirCfg
{
    const char *root;
    VerbaLinea *out;
    const char *dir;
    VerbaLinea *err_msg;
};

struct CliFilesRootEachContextCfg
{
    const char *root;
    void (*each)(const CliEachPathLengthCfg *args);
    void *context;
    int *git_pointer;
};

struct CliFilesCfg
{
    const CliFiles *files;
    unsigned int index;
};

struct CliFilesViewCfg
{
    const CliPicked *view;
    unsigned int index;
    char *path_out;
    const char *path;
};

struct CliFilesPathTypeCfg
{
    const CliFiles *files;
    const char *path;
};

struct CliFilesGitCfg
{
    int git;
    const char *path;
};

typedef struct
{
    int (*path_skip)(const CliFilesGitCfg *args);
} CliFilesGitNs;
EMBED_TABLE_LAYOUT(CliFilesGitNs, path_skip);
EMBED_TABLE_STORAGE CliFilesGitNs cli_files_git EMBED_UNUSED = {
    .path_skip = cli_files_path_skip,
};

typedef struct
{
    int (*track)(const CliFilesRootPathCfg *args);
    int (*write_part)(const CliFilesRootPathCfg *args);
} CliFilesRootPathNs;
EMBED_TABLE_LAYOUT(CliFilesRootPathNs, track, write_part);
EMBED_TABLE_STORAGE CliFilesRootPathNs cli_files_root_path EMBED_UNUSED = {
    .track = cli_files_track,
    .write_part = cli_files_write_part,
};

#endif
