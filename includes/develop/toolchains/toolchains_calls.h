// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// toolchains_calls.h: the part of toolchains.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef TOOLCHAINS_CALLS_H
#define TOOLCHAINS_CALLS_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/system_calls/query_calls.h"
#include "../../base/system_calls/system_calls.h"
#include "../../text/json_tree/json_tree_calls.h"
#include "embed_dispatch_layout.h"

typedef struct ToolchainsJsonCfg ToolchainsJsonCfg;
typedef struct ToolchainsJsonCountCfg ToolchainsJsonCountCfg;
typedef struct ToolchainsErrMsgCfg ToolchainsErrMsgCfg;
typedef struct ToolchainsVersionsCfg ToolchainsVersionsCfg;
typedef struct ToolchainsIdCfg ToolchainsIdCfg;
typedef struct ToolchainsCountCfg ToolchainsCountCfg;
typedef struct ToolchainsFolderCfg ToolchainsFolderCfg;
typedef struct ToolchainsDirCfg ToolchainsDirCfg;
typedef struct ToolchainsCountPathCfg ToolchainsCountPathCfg;
typedef struct ToolchainsJsonManifestCfg ToolchainsJsonManifestCfg;
typedef struct ToolchainsJsonDirCfg ToolchainsJsonDirCfg;
typedef struct ToolchainsErrMsgFolderCfg ToolchainsErrMsgFolderCfg;
typedef struct ToolchainsJsonNodesMoreCfg ToolchainsJsonNodesMoreCfg;
typedef struct ToolchainsNamesCfg ToolchainsNamesCfg;
typedef struct ToolchainsIdErrMsgCfg ToolchainsIdErrMsgCfg;
typedef struct ToolchainsIdProgramCfg ToolchainsIdProgramCfg;
typedef struct ToolchainsErrMsgFolderOnPathCfg ToolchainsErrMsgFolderOnPathCfg;
typedef struct ToolchainsErrMsgNameCfg ToolchainsErrMsgNameCfg;
typedef struct ToolchainsIdFolderCfg ToolchainsIdFolderCfg;
typedef struct ToolchainsContextCfg ToolchainsContextCfg;
typedef struct ToolchainsIdPathCfg ToolchainsIdPathCfg;
typedef struct ToolchainsJsonMapCfg ToolchainsJsonMapCfg;
typedef struct ToolchainsEachCfg ToolchainsEachCfg;
typedef struct ToolchainsDirKeyCfg ToolchainsDirKeyCfg;
typedef struct ToolchainsCfg ToolchainsCfg;
typedef struct ToolchainsEnvironmentCfg ToolchainsEnvironmentCfg;
typedef struct ToolchainsRootCfg ToolchainsRootCfg;

#define PATH_TEXT QUERY_ENVIRONMENT_MAX_LEN

// the max folders a tree's environment puts first on the PATH
#define ENVIRONMENT_BINS 16u

// The tree's own environment, as envs finds one: the folders it puts first on the PATH, and its Python where it has
// one. Also its folder in the tree
typedef struct
{
    char bin[ENVIRONMENT_BINS][PATH_MAX_LEN];
    unsigned int bins;
    char python[PATH_MAX_LEN];
    int has_python;
    char place[PATH_MAX_LEN];
} TreeEnvironment;

// "windows", "macos" or "linux": the key toolchains.json gives each system's pages and folders under
const char *toolchains_system(void);
// orior's own toolchains, then the reader's, without those for another system. The code reads them into `json` in a
// cell of its own, sized to both texts. That cell has `nodes_more` nodes and `text_more` bytes over for what the caller
// makes after, and buf_release releases it. Returns the array of them, or JSON_NONE where the tree is
// full (toolchains.c)
unsigned int toolchains_manifest(const ToolchainsJsonNodesMoreCfg *args);
// the toolchain of `id`, or JSON_NONE with why given where the program knows none (toolchains.c)
unsigned int toolchains_tool(const ToolchainsJsonManifestCfg *args);
// the member of a map this system's key names, else its "any", JSON_NONE where it has neither
unsigned int toolchains_for_system(const ToolchainsJsonMapCfg *args);
// the first of the programs `names`, `count` of them, that is a file in the folder `dir`, into `path`, sized for
// PATH_MAX_LEN. `found` is the program of the tool found in `dir`, or EMBED_NULL. Where `dir` contains none of the
// names and `found` is a link, the folder of the file that it leads to comes next. A Linux system links /usr/bin/clang
// into the folder of its version, and the other programs of LLVM are only there. Returns 1, or 0 where no folder
// contains one (toolchains.c)
int toolchains_program_in(const ToolchainsDirCfg *args);
// the same for a tool's `programs` (toolchains.c)
int toolchains_tool_program_in(const ToolchainsJsonDirCfg *args);
// A list of paths in a movable cell, each PATH_MAX_LEN bytes, which grows as the code adds paths. That is the cell,
// how many paths there are and the capacity. The value `{EMBED_NULL, 0u, 0u}` is the empty list
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned int count;
    unsigned int capacity;
} ToolchainsPaths;
// a list and a path for toolchains_paths_add and toolchains_paths_release. A caller reads the path `at` through
// the cell, PATH_MAX_LEN bytes at `at` times PATH_MAX_LEN
typedef struct
{
    ToolchainsPaths *paths;
    const char *path;
} ToolchainsPathsCfg;
// the path `path` added at the end of `paths`. Where it does not fit, the cell grows to twice its capacity. Returns 1,
// or 0 where the path does not fit PATH_MAX_LEN bytes or the cells refuse the growth, with the list as it was
// (toolchains.c)
int toolchains_paths_add(const ToolchainsPathsCfg *args);
// the list's cell given back, and the list empty (toolchains.c)
void toolchains_paths_release(const ToolchainsPathsCfg *args);
// the folders a pattern of toolchains.json names, newest first where a * is for a version, each that is a folder
// added to `paths`: their count after
unsigned int toolchains_folders_get(const ToolchainsCountCfg *args);
// a folder in the form that the code compares PATH entries in, into `key`, sized for PATH_MAX_LEN. That is without
// a separator at its end, and on Windows with case aside (toolchains.c)
void toolchains_key_get(const ToolchainsDirKeyCfg *args);

// the tree at `root`, made the tree whose own tools come first on the PATH (toolchains_path.c)
void toolchains_set_tree(const ToolchainsRootCfg *args);
// the tree's own tools' folders that exist, node_modules/.bin for npm's and vendor/bin for Composer's, into `folders`,
// sized for `capacity`. Returns their count (toolchains_path.c)
unsigned int toolchains_tree_tools(const ToolchainsCountCfg *args);
// the tree's environment set, or none where `environment` is EMBED_NULL (toolchains_path.c)
void toolchains_set_environment(const ToolchainsEnvironmentCfg *args);
// the tree's environment into `environment`: 1, or 0 where the code set none (toolchains_path.c)
int toolchains_environment(const ToolchainsCfg *args);
// the PATH's folders, in order and each once, into `folders`, sized for `capacity`: their count. First come the tree's
// own tools' folders, then on Windows the system's and the reader's as the registry stores them now. Then the PATH that
// the program started with, then the folders that the login shell's PATH adds, once the code read it
// (toolchains_path.c)
unsigned int toolchains_path_folders(const ToolchainsCountCfg *args);
// the PATH's folders as toolchains_path_folders reads them, in a cell counted to `owner` and sized to the max that
// their texts name. The call buf_release gives the cell back. Returns the folders, with their count into
// `count`, or EMBED_NULL with 0 where the code cannot get the cell (toolchains_path.c)
char (*toolchains_path_allocated(unsigned int *count, const CellOwner *owner))[PATH_MAX_LEN];
// the first of `count` program `names` found in the PATH's folders, in their order, into `program`, sized for
// PATH_MAX_LEN: 1, or 0 where none contains one
int toolchains_on_path(const ToolchainsNamesCfg *args);
// the PATH that a program gets when the reader opens it on its own and not from orior, as its folders. On Windows that
// is the system's and the reader's as the registry stores them. Elsewhere it is the PATH that the program started with,
// without the folders that the program puts ahead of it for its jobs (toolchains_path.c)
unsigned int toolchains_system_path(const ToolchainsCountCfg *args);
// the PATH that every step runs with, into `path`, sized for `size`. That is the tree's environment's folders, its own
// tools' folders, the folders that the reader gave for toolchains, then the PATH's folders (toolchains_path.c)
void toolchains_run_path(const ToolchainsCountPathCfg *args);
// the same PATH with `ahead`, `count` folders, in front of it (toolchains_path.c)
void toolchains_run_path_with(const ToolchainsCountPathCfg *args);
// Folders in a movable cell that the process holds: the cell, with each folder PATH_MAX_LEN bytes from its place
// and terminated, and how many. The cell is EMBED_NULL with a count of 0 where the cells cannot meet them
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned int count;
} ToolchainsFolders;
// the PATH that every step runs with, as its folders. The code reads them again at each call into the process's cell,
// which grows when the folders outgrow it (toolchains_path.c)
ToolchainsFolders toolchains_run_folders(void);
// the folders of the PATH that a program gets when the reader opens it on its own, read the same way
// (toolchains_path.c)
ToolchainsFolders toolchains_system_folders(void);
// the folders that exist of those written by system as `positions` writes them, each pattern's in order, added to
// `paths`: their count after
unsigned int toolchains_folders_for(const ToolchainsJsonCountCfg *args);
// `path` with `folder` added at its end into `out`, sized for `size`: 1, or 0 where it is there already
int toolchains_join(const ToolchainsFolderCfg *args);
// orior's own folder into `folder`, sized for PATH_MAX_LEN, and whether it is on the PATH. 1, or 0 with why given
// (toolchains_own.c)
int toolchains_own(const ToolchainsErrMsgFolderOnPathCfg *args);
// a folder added to the reader's own PATH, for every terminal and program that starts after. The word `orior` adds
// orior's own folder, and a tool's id adds the folder that the code found its program in. The folder goes into
// `folder`. 1, or 0 with why given (toolchains_own.c)
int toolchains_add_to_path(const ToolchainsErrMsgFolderCfg *args);
// the folder `folder` put on the reader's own PATH, as add_to_path puts a tool's folder on. 1, or 0 with why given
// (toolchains_own.c)
int toolchains_path_folder_add(const ToolchainsErrMsgFolderCfg *args);
// the folder `folder` taken off the reader's own PATH again. 1, or 0 with why given (toolchains_own.c)
int toolchains_path_folder_remove(const ToolchainsErrMsgFolderCfg *args);
// the line `what` put at the end of each of the reader's shell profiles. A line that is there already stays as it is.
// 1, or 0 with why given (toolchains_own.c)
int toolchains_profile_line_add(const ToolchainsErrMsgFolderCfg *args);
// the line `what` taken out of each of the reader's shell profiles again. 1, or 0 with why given (toolchains_own.c)
int toolchains_profile_line_remove(const ToolchainsErrMsgFolderCfg *args);

struct ToolchainsJsonCountCfg
{
    const Json *json;
    ToolchainsPaths *paths;
    unsigned int by_system;
};

struct ToolchainsCountCfg
{
    unsigned int count;
    const char *pattern;
    char (*folders)[PATH_MAX_LEN];
    unsigned int capacity;
    ToolchainsPaths *paths;
};

struct ToolchainsFolderCfg
{
    const char *folder_read;
    unsigned long long size;
    const char *path_read;
    char *out_capacity;
};

struct ToolchainsDirCfg
{
    const char *dir;
    const char *found;
    const char *const *names;
    unsigned int count;
    char *path;
};

struct ToolchainsCountPathCfg
{
    unsigned int count;
    char *path;
    unsigned long long size;
    const char (*ahead)[PATH_MAX_LEN];
};

struct ToolchainsJsonManifestCfg
{
    Json *json_out;
    unsigned int manifest;
    const char *id;
    VerbaLinea *err_msg;
};

struct ToolchainsJsonDirCfg
{
    const Json *json;
    const char *dir;
    char *path;
    unsigned int tool;
};

struct ToolchainsErrMsgFolderCfg
{
    VerbaLinea *err_msg;
    char *folder;
    const char *what;
};

struct ToolchainsJsonNodesMoreCfg
{
    Json *json_out;
    unsigned int nodes_more;
    unsigned long long text_more;
};

struct ToolchainsNamesCfg
{
    const char *const *names;
    unsigned int count;
    char *program;
};

struct ToolchainsErrMsgFolderOnPathCfg
{
    VerbaLinea *err_msg;
    char *folder;
    int *on_path;
};

struct ToolchainsJsonMapCfg
{
    const Json *json;
    unsigned int map;
};

struct ToolchainsDirKeyCfg
{
    const char *dir;
    char *key;
};

struct ToolchainsCfg
{
    TreeEnvironment *environment_out;
};

struct ToolchainsEnvironmentCfg
{
    const TreeEnvironment *environment;
};

struct ToolchainsRootCfg
{
    const char *root;
};

typedef struct
{
    int (*on_path)(const ToolchainsNamesCfg *args);
} ToolchainsNamesNs;
EMBED_TABLE_LAYOUT(ToolchainsNamesNs, on_path);
EMBED_TABLE_STORAGE ToolchainsNamesNs toolchains_names EMBED_UNUSED = {
    .on_path = toolchains_on_path,
};

typedef struct
{
    int (*add_to_path)(const ToolchainsErrMsgFolderCfg *args);
    int (*path_folder_add)(const ToolchainsErrMsgFolderCfg *args);
    int (*path_folder_remove)(const ToolchainsErrMsgFolderCfg *args);
    int (*profile_line_add)(const ToolchainsErrMsgFolderCfg *args);
    int (*profile_line_remove)(const ToolchainsErrMsgFolderCfg *args);
} ToolchainsErrMsgFolderNs;
EMBED_TABLE_LAYOUT(ToolchainsErrMsgFolderNs, add_to_path, path_folder_add, path_folder_remove, profile_line_add,
                   profile_line_remove);
EMBED_TABLE_STORAGE ToolchainsErrMsgFolderNs toolchains_err_msg_folder EMBED_UNUSED = {
    .add_to_path = toolchains_add_to_path,
    .path_folder_add = toolchains_path_folder_add,
    .path_folder_remove = toolchains_path_folder_remove,
    .profile_line_add = toolchains_profile_line_add,
    .profile_line_remove = toolchains_profile_line_remove,
};

#endif
