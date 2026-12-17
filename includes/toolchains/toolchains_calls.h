// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// toolchains_calls.h: the part of toolchains.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef TOOLCHAINS_CALLS_H
#define TOOLCHAINS_CALLS_H
#include "../callback_cfg/callback_cfg.h"
#include "../json_tree/json_tree_calls.h"
#include "../system_calls/query_calls.h"
#include "../system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

typedef struct CliToolchainsJsonCfg CliToolchainsJsonCfg;
typedef struct CliToolchainsJsonCountCfg CliToolchainsJsonCountCfg;
typedef struct CliToolchainsErrMsgCfg CliToolchainsErrMsgCfg;
typedef struct CliToolchainsVersionsCfg CliToolchainsVersionsCfg;
typedef struct CliToolchainsIdCfg CliToolchainsIdCfg;
typedef struct CliToolchainsCountCfg CliToolchainsCountCfg;
typedef struct CliToolchainsFolderCfg CliToolchainsFolderCfg;
typedef struct CliToolchainsDirCfg CliToolchainsDirCfg;
typedef struct CliToolchainsCountPathCfg CliToolchainsCountPathCfg;
typedef struct CliToolchainsJsonManifestCfg CliToolchainsJsonManifestCfg;
typedef struct CliToolchainsJsonDirCfg CliToolchainsJsonDirCfg;
typedef struct CliToolchainsErrMsgFolderCfg CliToolchainsErrMsgFolderCfg;
typedef struct CliToolchainsJsonNodesMoreCfg CliToolchainsJsonNodesMoreCfg;
typedef struct CliToolchainsNamesCfg CliToolchainsNamesCfg;
typedef struct CliToolchainsIdErrMsgCfg CliToolchainsIdErrMsgCfg;
typedef struct CliToolchainsIdProgramCfg CliToolchainsIdProgramCfg;
typedef struct CliToolchainsErrMsgFolderOnPathCfg CliToolchainsErrMsgFolderOnPathCfg;
typedef struct CliToolchainsErrMsgNameCfg CliToolchainsErrMsgNameCfg;
typedef struct CliToolchainsIdFolderCfg CliToolchainsIdFolderCfg;
typedef struct CliToolchainsContextCfg CliToolchainsContextCfg;
typedef struct CliToolchainsIdPathCfg CliToolchainsIdPathCfg;
typedef struct CliToolchainsJsonMapCfg CliToolchainsJsonMapCfg;
typedef struct CliToolchainsEachCfg CliToolchainsEachCfg;
typedef struct CliToolchainsDirKeyCfg CliToolchainsDirKeyCfg;
typedef struct CliToolchainsCfg CliToolchainsCfg;
typedef struct CliToolchainsEnvironmentCfg CliToolchainsEnvironmentCfg;
typedef struct CliToolchainsRootCfg CliToolchainsRootCfg;

#define CLI_PATH_TEXT QUERY_ENVIRONMENT_MAX_LEN

// the max folders a tree's environment puts first on the PATH
#define CLI_ENVIRONMENT_BINS 16u

// The tree's own environment, as envs finds one: the folders it puts first on the PATH, and its Python where it has
// one. Also its folder in the tree
typedef struct
{
    char bin[CLI_ENVIRONMENT_BINS][CLI_PATH_MAX_LEN];
    unsigned int bins;
    char python[CLI_PATH_MAX_LEN];
    int has_python;
    char place[CLI_PATH_MAX_LEN];
} CliTreeEnvironment;

// "windows", "macos" or "linux": the key toolchains.json gives each system's pages and folders under
const char *cli_toolchains_system(void);
// orior's own toolchains, then the reader's, without those for another system. The code reads them into `json` in a
// cell of its own, sized to both texts. That cell has `nodes_more` nodes and `text_more` bytes over for what the caller
// makes after, and buf_release releases it. Returns the array of them, or CLI_JSON_NONE where the tree is
// full (toolchains.c)
unsigned int cli_toolchains_manifest(const CliToolchainsJsonNodesMoreCfg *args);
// the toolchain of `id`, or CLI_JSON_NONE with why given where impero knows none (toolchains.c)
unsigned int cli_toolchains_tool(const CliToolchainsJsonManifestCfg *args);
// the member of a map this system's key names, else its "any", CLI_JSON_NONE where it has neither
unsigned int cli_toolchains_for_system(const CliToolchainsJsonMapCfg *args);
// the first of the programs `names`, `count` of them, that is a file in the folder `dir`, into `path`, sized for
// CLI_PATH_MAX_LEN. Returns 1, or 0 where the folder contains none (toolchains.c)
int cli_toolchains_program_in(const CliToolchainsDirCfg *args);
// the same for a tool's `programs` (toolchains.c)
int cli_toolchains_tool_program_in(const CliToolchainsJsonDirCfg *args);
// A list of paths in a movable cell, each CLI_PATH_MAX_LEN bytes, which grows as the code adds paths. That is the cell,
// how many paths there are and the capacity. The value `{NULL, 0u, 0u}` is the empty list
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned int count;
    unsigned int capacity;
} CliToolchainsPaths;
// a list and a path for cli_toolchains_paths_add and cli_toolchains_paths_release. A caller reads the path `at` through
// the cell, CLI_PATH_MAX_LEN bytes at `at` times CLI_PATH_MAX_LEN
typedef struct
{
    CliToolchainsPaths *paths;
    const char *path;
} CliToolchainsPathsCfg;
// the path `path` added at the end of `paths`. Where it does not fit, the cell grows to twice its capacity. Returns 1,
// or 0 where the path does not fit CLI_PATH_MAX_LEN bytes or the cells refuse the growth, with the list as it was
// (toolchains.c)
int cli_toolchains_paths_add(const CliToolchainsPathsCfg *args);
// the list's cell given back, and the list empty (toolchains.c)
void cli_toolchains_paths_release(const CliToolchainsPathsCfg *args);
// the folders a pattern of toolchains.json names, newest first where a * is for a version, each that is a folder
// added to `paths`: their count after
unsigned int cli_toolchains_folders_get(const CliToolchainsCountCfg *args);
// a folder in the form that the code compares PATH entries in, into `key`, sized for CLI_PATH_MAX_LEN. That is without
// a separator at its end, and on Windows with case aside (toolchains.c)
void cli_toolchains_key_get(const CliToolchainsDirKeyCfg *args);

// the tree at `root`, made the tree whose own tools come first on the PATH (toolchains_path.c)
void cli_toolchains_set_tree(const CliToolchainsRootCfg *args);
// the tree's own tools' folders that exist, node_modules/.bin for npm's and vendor/bin for Composer's, into `folders`,
// sized for `capacity`. Returns their count (toolchains_path.c)
unsigned int cli_toolchains_tree_tools(const CliToolchainsCountCfg *args);
// the tree's environment set, or none where `environment` is NULL (toolchains_path.c)
void cli_toolchains_set_environment(const CliToolchainsEnvironmentCfg *args);
// the tree's environment into `environment`: 1, or 0 where the code set none (toolchains_path.c)
int cli_toolchains_environment(const CliToolchainsCfg *args);
// the PATH's folders, in order and each once, into `folders`, sized for `capacity`: their count. First come the tree's
// own tools' folders, then on Windows the system's and the reader's as the registry stores them now. Then the PATH that
// impero started with, then the folders that the login shell's PATH adds, once the code read it (toolchains_path.c)
unsigned int cli_toolchains_path_folders(const CliToolchainsCountCfg *args);
// the PATH's folders as cli_toolchains_path_folders reads them, in a cell counted to `owner` and sized to the max that
// their texts name. The call buf_release gives the cell back. Returns the folders, with their count into
// `count`, or NULL with 0 where the code cannot get the cell (toolchains_path.c)
char (*cli_toolchains_path_allocated(unsigned int *count, const CellOwner *owner))[CLI_PATH_MAX_LEN];
// the first of `count` program `names` found in the PATH's folders, in their order, into `program`, sized for
// CLI_PATH_MAX_LEN: 1, or 0 where none contains one
int cli_toolchains_on_path(const CliToolchainsNamesCfg *args);
// the PATH that a program gets when the reader opens it on its own and not from orior, as its folders. On Windows that
// is the system's and the reader's as the registry stores them. Elsewhere it is the PATH that impero started with,
// without the folders that impero puts ahead of it for its jobs (toolchains_path.c)
unsigned int cli_toolchains_system_path(const CliToolchainsCountCfg *args);
// the PATH that every step runs with, into `path`, sized for `size`. That is the tree's environment's folders, its own
// tools' folders, the folders that the reader gave for toolchains, then the PATH's folders (toolchains_path.c)
void cli_toolchains_run_path(const CliToolchainsCountPathCfg *args);
// the same PATH with `ahead`, `count` folders, in front of it (toolchains_path.c)
void cli_toolchains_run_path_with(const CliToolchainsCountPathCfg *args);
// Folders in a movable cell that the process holds: the cell, with each folder CLI_PATH_MAX_LEN bytes from its place
// and terminated, and how many. The cell is NULL with a count of 0 where the cells cannot meet them
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned int count;
} CliToolchainsFolders;
// the PATH that every step runs with, as its folders. The code reads them again at each call into the process's cell,
// which grows when the folders outgrow it (toolchains_path.c)
CliToolchainsFolders cli_toolchains_run_folders(void);
// the folders of the PATH that a program gets when the reader opens it on its own, read the same way
// (toolchains_path.c)
CliToolchainsFolders cli_toolchains_system_folders(void);
// the folders that exist of those written by system as `positions` writes them, each pattern's in order, added to
// `paths`: their count after
unsigned int cli_toolchains_folders_for(const CliToolchainsJsonCountCfg *args);
// `path` with `folder` added at its end into `out`, sized for `size`: 1, or 0 where it is there already
int cli_toolchains_join(const CliToolchainsFolderCfg *args);
// orior's own folder into `folder`, sized for CLI_PATH_MAX_LEN, and whether it is on the PATH. 1, or 0 with why given
// (toolchains_own.c)
int cli_toolchains_own(const CliToolchainsErrMsgFolderOnPathCfg *args);
// a folder added to the reader's own PATH, for every terminal and program that starts after. The word `orior` adds
// orior's own folder, and a tool's id adds the folder that the code found its program in. The folder goes into
// `folder`. 1, or 0 with why given (toolchains_own.c)
int cli_toolchains_add_to_path(const CliToolchainsErrMsgFolderCfg *args);
// the folder `folder` put on the reader's own PATH, as add_to_path puts a tool's folder on. 1, or 0 with why given
// (toolchains_own.c)
int cli_toolchains_path_folder_add(const CliToolchainsErrMsgFolderCfg *args);
// the folder `folder` taken off the reader's own PATH again. 1, or 0 with why given (toolchains_own.c)
int cli_toolchains_path_folder_remove(const CliToolchainsErrMsgFolderCfg *args);
// the line `what` put at the end of each of the reader's shell profiles. A line that is there already stays as it is.
// 1, or 0 with why given (toolchains_own.c)
int cli_toolchains_profile_line_add(const CliToolchainsErrMsgFolderCfg *args);
// the line `what` taken out of each of the reader's shell profiles again. 1, or 0 with why given (toolchains_own.c)
int cli_toolchains_profile_line_remove(const CliToolchainsErrMsgFolderCfg *args);

struct CliToolchainsJsonCountCfg
{
    const CliJson *json;
    CliToolchainsPaths *paths;
    unsigned int by_system;
};

struct CliToolchainsCountCfg
{
    unsigned int count;
    const char *pattern;
    char (*folders)[CLI_PATH_MAX_LEN];
    unsigned int capacity;
    CliToolchainsPaths *paths;
};

struct CliToolchainsFolderCfg
{
    const char *folder_read;
    unsigned long long size;
    const char *path_read;
    char *out_capacity;
};

struct CliToolchainsDirCfg
{
    const char *dir;
    const char *const *names;
    unsigned int count;
    char *path;
};

struct CliToolchainsCountPathCfg
{
    unsigned int count;
    char *path;
    unsigned long long size;
    const char (*ahead)[CLI_PATH_MAX_LEN];
};

struct CliToolchainsJsonManifestCfg
{
    CliJson *json_out;
    unsigned int manifest;
    const char *id;
    VerbaLinea *err_msg;
};

struct CliToolchainsJsonDirCfg
{
    const CliJson *json;
    const char *dir;
    char *path;
    unsigned int tool;
};

struct CliToolchainsErrMsgFolderCfg
{
    VerbaLinea *err_msg;
    char *folder;
    const char *what;
};

struct CliToolchainsJsonNodesMoreCfg
{
    CliJson *json_out;
    unsigned int nodes_more;
    unsigned long long text_more;
};

struct CliToolchainsNamesCfg
{
    const char *const *names;
    unsigned int count;
    char *program;
};

struct CliToolchainsErrMsgFolderOnPathCfg
{
    VerbaLinea *err_msg;
    char *folder;
    int *on_path;
};

struct CliToolchainsJsonMapCfg
{
    const CliJson *json;
    unsigned int map;
};

struct CliToolchainsDirKeyCfg
{
    const char *dir;
    char *key;
};

struct CliToolchainsCfg
{
    CliTreeEnvironment *environment_out;
};

struct CliToolchainsEnvironmentCfg
{
    const CliTreeEnvironment *environment;
};

struct CliToolchainsRootCfg
{
    const char *root;
};

typedef struct
{
    int (*on_path)(const CliToolchainsNamesCfg *args);
} CliToolchainsNamesNs;
EMBED_TABLE_LAYOUT(CliToolchainsNamesNs, on_path);
EMBED_TABLE_STORAGE CliToolchainsNamesNs cli_toolchains_names EMBED_UNUSED = {
    .on_path = cli_toolchains_on_path,
};

typedef struct
{
    int (*add_to_path)(const CliToolchainsErrMsgFolderCfg *args);
    int (*path_folder_add)(const CliToolchainsErrMsgFolderCfg *args);
    int (*path_folder_remove)(const CliToolchainsErrMsgFolderCfg *args);
    int (*profile_line_add)(const CliToolchainsErrMsgFolderCfg *args);
    int (*profile_line_remove)(const CliToolchainsErrMsgFolderCfg *args);
} CliToolchainsErrMsgFolderNs;
EMBED_TABLE_LAYOUT(CliToolchainsErrMsgFolderNs, add_to_path, path_folder_add, path_folder_remove, profile_line_add,
                   profile_line_remove);
EMBED_TABLE_STORAGE CliToolchainsErrMsgFolderNs cli_toolchains_err_msg_folder EMBED_UNUSED = {
    .add_to_path = cli_toolchains_add_to_path,
    .path_folder_add = cli_toolchains_path_folder_add,
    .path_folder_remove = cli_toolchains_path_folder_remove,
    .profile_line_add = cli_toolchains_profile_line_add,
    .profile_line_remove = cli_toolchains_profile_line_remove,
};

#endif
