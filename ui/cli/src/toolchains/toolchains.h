// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// toolchains.h: the toolchains that impero and the tree use, as toolchains.json lists them. That is the use of each,
// the programs that name it, the page to install it from on each system, and its usual install folders. The program
// impero installs none of them. It finds them, opens their install pages, and puts their folders on the reader's PATH
// on request. The file toolchains.c reads the manifest and its folders, and toolchains_added.c stores what the reader
// added. Also toolchains_chosen.c stores the folders that the reader chose, toolchains_path.c makes the PATH,
// toolchains_own.c changes the reader's own PATH, and toolchains_find.c finds each tool
//
// The code finds a tool in this order: the program that its variable names, such as ORIOR_PYTHON, then the reader's
// folder for it. Then the PATH, then its usual install folders. On Windows, the PATH that the code reads is what the
// registry stores now, the system's and the reader's. That comes ahead of the PATH that impero started with. Thus a
// folder that the reader added since shows without a new start of impero. The code passes over a program in a folder
// that `notIn` names: the bash in System32, WSL's, and the python in WindowsApps, the Store's stand-in
//
// A tree uses a tool that its jobs need, and one that the reader added. It uses one whose `uses` names a file's ending,
// such as `*.lean`, or a file's name, such as `CMakeLists.txt`, that the tree's view saw in its read. The window
// requests the versions of only those
//
// The code stores the folders that the reader gave in toolchains.json in orior's own folder, by tool. Every job and
// terminal that impero starts has them at the front of its PATH
//
// The reader adds toolchains and groups of their own. The code stores them in user_toolchains.json in orior's own
// folder as { "groups": [...], "tools": [...] }, each tool written as toolchains.json writes one. They come after
// orior's own in every list, each group after the groups that orior's tools are in. A group may be empty until the
// reader adds a tool to it. The reader can take out only what they added
//
// The code reads the manifest into a JSON tree that its caller passes, each tool an object of toolchains.json's own
// keys. The modules that start a tool's server, debugger, checker or formatter read those keys by name
#ifndef TOOLCHAINS_H
#define TOOLCHAINS_H
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../text/json_tree.h"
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

// the bytes of toolchains.json in the program (plugins_bundled.c, which the build writes)
extern const unsigned char g_cli_toolchains_json[];
extern const unsigned long long g_cli_toolchains_json_size;

// the max folders a PATH contains as impero reads it, and the max bytes of a PATH
#define CLI_PATH_FOLDERS 512u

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

// A tool as impero finds it. Its `state` is `"env"`, `"tree"`, `"chosen"`, `"path"`, `"found"` or `"missing"`. Those
// mean: by its variable, the tree's environment's Python, in the folder that the reader gave, or on the PATH. Else in
// one of its usual install folders but not on the PATH, or not found. Also the program that the code found and its
// folder, where it found one
typedef struct
{
    const char *state;
    char program[CLI_PATH_MAX_LEN];
    char folder[CLI_PATH_MAX_LEN];
    int has_program;
} CliFound;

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

// every group, passed to `each`, in the order that the sheet and the command line list them. First come those of
// orior's tools as they first come, then those that the reader added (toolchains_added.c)
void cli_toolchains_groups(const CliToolchainsEachCfg *args);
// the reader's toolchain made of the JSON object at `tool`, added, with its id made from its name where it has none.
// Its group comes with it where the group is new, and its id goes into `id`, sized for CLI_NAME_MAX_LEN. 1, or 0 with
// why given (toolchains_added.c)
int cli_toolchains_add(const CliToolchainsErrMsgCfg *args);
// an empty group of the reader's, added. 1, or 0 with why given (toolchains_added.c)
int cli_toolchains_add_group(const CliToolchainsErrMsgNameCfg *args);
// a toolchain that the reader added, taken out, and the folder that they gave for it. 1, or 0 with why given
// (toolchains_added.c)
int cli_toolchains_remove(const CliToolchainsIdErrMsgCfg *args);
// an empty group of the reader's, taken out. 1, or 0 with why given (toolchains_added.c)
int cli_toolchains_remove_group(const CliToolchainsErrMsgNameCfg *args);
// the folder that the reader gave impero for tool `id`, into `folder`, sized for CLI_PATH_MAX_LEN. Returns 1, or 0
// where they gave none, or one past that room (toolchains_chosen.c)
int cli_toolchains_on_choose(const CliToolchainsIdFolderCfg *args);
// impero made to use `folder` for tool `id`, which must contain one of the tool's programs. The program that the code
// finds there goes into `program`. 1, or 0 with why given (toolchains_chosen.c)
int cli_toolchains_choose(const CliToolchainsIdCfg *args);
// the folder for tool `id` forgotten. 1, or 0 with why given (toolchains_chosen.c)
int cli_toolchains_forget(const CliToolchainsIdErrMsgCfg *args);
// each folder the reader gave, by tool, passed to `each`
void cli_toolchains_chosen_each(const CliToolchainsContextCfg *args);
// whether the reader added the tool `id`
int cli_toolchains_on_add(const CliToolchainsIdFolderCfg *args);
// the folder of the program that imp finds for tool `id`, found as cli_toolchains_where finds it, into `folder`, sized
// for CLI_PATH_MAX_LEN. 1, or 0 where it finds none (toolchains_find.c)
int cli_toolchains_found_folder(const CliToolchainsIdFolderCfg *args);
// the program impero runs for tool `id` where the reader gave a folder for it, into `path`: 1, or 0 where none
int cli_toolchains_chosen_program(const CliToolchainsIdPathCfg *args);

// the max folders of the tree's own tools
#define CLI_TREE_TOOLS 2u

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

// a tool as the module's opening declares, and Python as the tree's environment has it first where the tree has one.
// Its folders found on `path`, `count` of them, go into `found` (toolchains_find.c)
void cli_toolchains_find(const CliToolchainsJsonCfg *args);
// every toolchain, as impero finds it now, written as the window reads it. Each has its version where the window
// requested one and `versions` asks for versions. It also says whether the tree uses it, as `seen` reports of a name or
// an ending that its view saw, given `context`. That is none where `seen` is NULL (toolchains_find.c)
void cli_toolchains_check(const CliToolchainsVersionsCfg *args);
// what tool `id` reports as its version, into `out`. That is the first line it writes with a dotted number in it, such
// as 13.3, which a copyright's years are not. 1, or 0 with why given (toolchains_find.c)
int cli_toolchains_version(const CliToolchainsIdErrMsgCfg *args);
// the shell line that installs tool `id` on this system. 1, or 0 with why given (toolchains_find.c)
int cli_toolchains_setup_line(const CliToolchainsIdErrMsgCfg *args);
// the install page of tool `id` for this system, opened in the browser, with its address into `out`. 1, or 0 with why
// given (toolchains_find.c)
int cli_toolchains_open_install(const CliToolchainsIdErrMsgCfg *args);
// The path of a program of tool `id` into `out`. The search finds the tool as the listing finds it. It reads the
// tool's setting, the folder the reader chose, the PATH, then the folders that toolchains.json names. `program` names
// a program beside the one found, as nvdisasm is beside nvcc, and NULL takes the one found. 1, or 0 with why given and
// how to give the folder (toolchains_find.c)
int cli_toolchains_where(const CliToolchainsIdProgramCfg *args);

struct CliToolchainsJsonCfg
{
    const CliJson *json;
    unsigned int count;
    unsigned int tool;
    const char (*path_callback)[CLI_PATH_MAX_LEN];
    CliFound *found;
};

struct CliToolchainsJsonCountCfg
{
    const CliJson *json;
    CliToolchainsPaths *paths;
    unsigned int by_system;
};

struct CliToolchainsErrMsgCfg
{
    VerbaLinea *err_msg;
    unsigned int tool;
    const CliJson *supplied;
    char *id_out;
};

struct CliToolchainsVersionsCfg
{
    int versions;
    int (*seen)(const CliEachTypeCfg *args);
    const void *context_read;
    VerbaLinea *out;
};

struct CliToolchainsIdCfg
{
    const char *id;
    VerbaLinea *err_msg;
    const char *folder_read;
    char *program;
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

struct CliToolchainsIdErrMsgCfg
{
    const char *id;
    VerbaLinea *err_msg;
    VerbaLinea *out;
};

struct CliToolchainsIdProgramCfg
{
    const char *id;
    const char *program;
    VerbaLinea *out;
    VerbaLinea *err_msg;
};

struct CliToolchainsErrMsgFolderOnPathCfg
{
    VerbaLinea *err_msg;
    char *folder;
    int *on_path;
};

struct CliToolchainsErrMsgNameCfg
{
    VerbaLinea *err_msg;
    const char *name;
};

struct CliToolchainsIdFolderCfg
{
    const char *id;
    char *folder;
};

struct CliToolchainsContextCfg
{
    void *context;
    void (*each_callback)(const CliEachIdFolderCfg *args);
};

struct CliToolchainsIdPathCfg
{
    const char *id;
    char *path;
};

struct CliToolchainsJsonMapCfg
{
    const CliJson *json;
    unsigned int map;
};

struct CliToolchainsEachCfg
{
    void (*each)(const CliEachGroupCfg *args);
    void *context;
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
    unsigned int (*manifest)(const CliToolchainsJsonNodesMoreCfg *args);
} CliToolchainsJsonNodesMoreNs;
EMBED_TABLE_LAYOUT(CliToolchainsJsonNodesMoreNs, manifest);
EMBED_TABLE_STORAGE CliToolchainsJsonNodesMoreNs cli_toolchains_json_nodes_more EMBED_UNUSED = {
    .manifest = cli_toolchains_manifest,
};

typedef struct
{
    unsigned int (*tool)(const CliToolchainsJsonManifestCfg *args);
} CliToolchainsJsonManifestNs;
EMBED_TABLE_LAYOUT(CliToolchainsJsonManifestNs, tool);
EMBED_TABLE_STORAGE CliToolchainsJsonManifestNs cli_toolchains_json_manifest EMBED_UNUSED = {
    .tool = cli_toolchains_tool,
};

typedef struct
{
    unsigned int (*for_system)(const CliToolchainsJsonMapCfg *args);
} CliToolchainsJsonMapNs;
EMBED_TABLE_LAYOUT(CliToolchainsJsonMapNs, for_system);
EMBED_TABLE_STORAGE CliToolchainsJsonMapNs cli_toolchains_json_map EMBED_UNUSED = {
    .for_system = cli_toolchains_for_system,
};

typedef struct
{
    int (*program_in)(const CliToolchainsDirCfg *args);
} CliToolchainsDirNs;
EMBED_TABLE_LAYOUT(CliToolchainsDirNs, program_in);
EMBED_TABLE_STORAGE CliToolchainsDirNs cli_toolchains_dir EMBED_UNUSED = {
    .program_in = cli_toolchains_program_in,
};

typedef struct
{
    int (*tool_program_in)(const CliToolchainsJsonDirCfg *args);
} CliToolchainsJsonDirNs;
EMBED_TABLE_LAYOUT(CliToolchainsJsonDirNs, tool_program_in);
EMBED_TABLE_STORAGE CliToolchainsJsonDirNs cli_toolchains_json_dir EMBED_UNUSED = {
    .tool_program_in = cli_toolchains_tool_program_in,
};

typedef struct
{
    unsigned int (*folders_get)(const CliToolchainsCountCfg *args);
    unsigned int (*tree_tools)(const CliToolchainsCountCfg *args);
    unsigned int (*path_folders)(const CliToolchainsCountCfg *args);
    unsigned int (*system_path)(const CliToolchainsCountCfg *args);
} CliToolchainsCountNs;
EMBED_TABLE_LAYOUT(CliToolchainsCountNs, folders_get, tree_tools, path_folders, system_path);
EMBED_TABLE_STORAGE CliToolchainsCountNs cli_toolchains_count EMBED_UNUSED = {
    .folders_get = cli_toolchains_folders_get,
    .tree_tools = cli_toolchains_tree_tools,
    .path_folders = cli_toolchains_path_folders,
    .system_path = cli_toolchains_system_path,
};

typedef struct
{
    void (*key_get)(const CliToolchainsDirKeyCfg *args);
} CliToolchainsDirKeyNs;
EMBED_TABLE_LAYOUT(CliToolchainsDirKeyNs, key_get);
EMBED_TABLE_STORAGE CliToolchainsDirKeyNs cli_toolchains_dir_key EMBED_UNUSED = {
    .key_get = cli_toolchains_key_get,
};

typedef struct
{
    void (*groups)(const CliToolchainsEachCfg *args);
} CliToolchainsEachNs;
EMBED_TABLE_LAYOUT(CliToolchainsEachNs, groups);
EMBED_TABLE_STORAGE CliToolchainsEachNs cli_toolchains_each EMBED_UNUSED = {
    .groups = cli_toolchains_groups,
};

typedef struct
{
    int (*add)(const CliToolchainsErrMsgCfg *args);
} CliToolchainsErrMsgNs;
EMBED_TABLE_LAYOUT(CliToolchainsErrMsgNs, add);
EMBED_TABLE_STORAGE CliToolchainsErrMsgNs cli_toolchains_err_msg EMBED_UNUSED = {
    .add = cli_toolchains_add,
};

typedef struct
{
    int (*add_group)(const CliToolchainsErrMsgNameCfg *args);
    int (*remove_group)(const CliToolchainsErrMsgNameCfg *args);
} CliToolchainsErrMsgNameNs;
EMBED_TABLE_LAYOUT(CliToolchainsErrMsgNameNs, add_group, remove_group);
EMBED_TABLE_STORAGE CliToolchainsErrMsgNameNs cli_toolchains_err_msg_name EMBED_UNUSED = {
    .add_group = cli_toolchains_add_group,
    .remove_group = cli_toolchains_remove_group,
};

typedef struct
{
    int (*remove)(const CliToolchainsIdErrMsgCfg *args);
    int (*forget)(const CliToolchainsIdErrMsgCfg *args);
    int (*version)(const CliToolchainsIdErrMsgCfg *args);
    int (*setup_line)(const CliToolchainsIdErrMsgCfg *args);
    int (*open_install)(const CliToolchainsIdErrMsgCfg *args);
} CliToolchainsIdErrMsgNs;
EMBED_TABLE_LAYOUT(CliToolchainsIdErrMsgNs, remove, forget, version, setup_line, open_install);
EMBED_TABLE_STORAGE CliToolchainsIdErrMsgNs cli_toolchains_id_err_msg EMBED_UNUSED = {
    .remove = cli_toolchains_remove,
    .forget = cli_toolchains_forget,
    .version = cli_toolchains_version,
    .setup_line = cli_toolchains_setup_line,
    .open_install = cli_toolchains_open_install,
};

typedef struct
{
    int (*where)(const CliToolchainsIdProgramCfg *args);
} CliToolchainsIdProgramNs;
EMBED_TABLE_LAYOUT(CliToolchainsIdProgramNs, where);
EMBED_TABLE_STORAGE CliToolchainsIdProgramNs cli_toolchains_id_program EMBED_UNUSED = {
    .where = cli_toolchains_where,
};

typedef struct
{
    int (*choose)(const CliToolchainsIdFolderCfg *args);
    int (*add)(const CliToolchainsIdFolderCfg *args);
    int (*found)(const CliToolchainsIdFolderCfg *args);
} CliToolchainsIdFolderNs;
EMBED_TABLE_LAYOUT(CliToolchainsIdFolderNs, choose, add, found);
EMBED_TABLE_STORAGE CliToolchainsIdFolderNs cli_toolchains_id_folder EMBED_UNUSED = {
    .choose = cli_toolchains_on_choose,
    .add = cli_toolchains_on_add,
    .found = cli_toolchains_found_folder,
};

typedef struct
{
    int (*choose)(const CliToolchainsIdCfg *args);
} CliToolchainsIdNs;
EMBED_TABLE_LAYOUT(CliToolchainsIdNs, choose);
EMBED_TABLE_STORAGE CliToolchainsIdNs cli_toolchains_id EMBED_UNUSED = {
    .choose = cli_toolchains_choose,
};

typedef struct
{
    void (*chosen_each)(const CliToolchainsContextCfg *args);
} CliToolchainsContextNs;
EMBED_TABLE_LAYOUT(CliToolchainsContextNs, chosen_each);
EMBED_TABLE_STORAGE CliToolchainsContextNs cli_toolchains_context EMBED_UNUSED = {
    .chosen_each = cli_toolchains_chosen_each,
};

typedef struct
{
    int (*chosen_program)(const CliToolchainsIdPathCfg *args);
} CliToolchainsIdPathNs;
EMBED_TABLE_LAYOUT(CliToolchainsIdPathNs, chosen_program);
EMBED_TABLE_STORAGE CliToolchainsIdPathNs cli_toolchains_id_path EMBED_UNUSED = {
    .chosen_program = cli_toolchains_chosen_program,
};

typedef struct
{
    void (*set_tree)(const CliToolchainsRootCfg *args);
} CliToolchainsRootNs;
EMBED_TABLE_LAYOUT(CliToolchainsRootNs, set_tree);
EMBED_TABLE_STORAGE CliToolchainsRootNs cli_toolchains_root EMBED_UNUSED = {
    .set_tree = cli_toolchains_set_tree,
};

typedef struct
{
    void (*set_environment)(const CliToolchainsEnvironmentCfg *args);
} CliToolchainsEnvironmentNs;
EMBED_TABLE_LAYOUT(CliToolchainsEnvironmentNs, set_environment);
EMBED_TABLE_STORAGE CliToolchainsEnvironmentNs cli_toolchains_environment_table EMBED_UNUSED = {
    .set_environment = cli_toolchains_set_environment,
};

typedef struct
{
    int (*environment)(const CliToolchainsCfg *args);
} CliToolchainsNs;
EMBED_TABLE_LAYOUT(CliToolchainsNs, environment);
EMBED_TABLE_STORAGE CliToolchainsNs cli_toolchains_table EMBED_UNUSED = {
    .environment = cli_toolchains_environment,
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
    void (*run_path)(const CliToolchainsCountPathCfg *args);
    void (*run_path_with)(const CliToolchainsCountPathCfg *args);
} CliToolchainsCountPathNs;
EMBED_TABLE_LAYOUT(CliToolchainsCountPathNs, run_path, run_path_with);
EMBED_TABLE_STORAGE CliToolchainsCountPathNs cli_toolchains_count_path EMBED_UNUSED = {
    .run_path = cli_toolchains_run_path,
    .run_path_with = cli_toolchains_run_path_with,
};

typedef struct
{
    unsigned int (*folders_for)(const CliToolchainsJsonCountCfg *args);
} CliToolchainsJsonCountNs;
EMBED_TABLE_LAYOUT(CliToolchainsJsonCountNs, folders_for);
EMBED_TABLE_STORAGE CliToolchainsJsonCountNs cli_toolchains_json_count EMBED_UNUSED = {
    .folders_for = cli_toolchains_folders_for,
};

typedef struct
{
    int (*join)(const CliToolchainsFolderCfg *args);
} CliToolchainsFolderNs;
EMBED_TABLE_LAYOUT(CliToolchainsFolderNs, join);
EMBED_TABLE_STORAGE CliToolchainsFolderNs cli_toolchains_folder EMBED_UNUSED = {
    .join = cli_toolchains_join,
};

typedef struct
{
    int (*own)(const CliToolchainsErrMsgFolderOnPathCfg *args);
} CliToolchainsErrMsgFolderOnPathNs;
EMBED_TABLE_LAYOUT(CliToolchainsErrMsgFolderOnPathNs, own);
EMBED_TABLE_STORAGE CliToolchainsErrMsgFolderOnPathNs cli_toolchains_err_msg_folder_on_path EMBED_UNUSED = {
    .own = cli_toolchains_own,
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

typedef struct
{
    void (*find)(const CliToolchainsJsonCfg *args);
} CliToolchainsJsonNs;
EMBED_TABLE_LAYOUT(CliToolchainsJsonNs, find);
EMBED_TABLE_STORAGE CliToolchainsJsonNs cli_toolchains_json EMBED_UNUSED = {
    .find = cli_toolchains_find,
};

typedef struct
{
    void (*check)(const CliToolchainsVersionsCfg *args);
} CliToolchainsVersionsNs;
EMBED_TABLE_LAYOUT(CliToolchainsVersionsNs, check);
EMBED_TABLE_STORAGE CliToolchainsVersionsNs cli_toolchains_versions EMBED_UNUSED = {
    .check = cli_toolchains_check,
};

#endif
