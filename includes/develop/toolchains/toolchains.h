// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// toolchains.h: the toolchains that the program and the tree use, as toolchains.json lists them. That is the use of
// each, the programs that name it, the page to install it from on each system, and its usual install folders. The
// program installs none of them. It finds them, opens their install pages, and puts their folders on the reader's PATH
// on request. The file toolchains.c reads the manifest and its folders, and toolchains_added.c stores what the reader
// added. Also toolchains_chosen.c stores the folders that the reader chose, toolchains_path.c makes the PATH,
// toolchains_own.c changes the reader's own PATH, and toolchains_find.c finds each tool
//
// The code finds a tool in this order: the program that its variable names, such as ORIOR_PYTHON, then the reader's
// folder for it. Then the PATH, then its usual install folders. On Windows, the PATH that the code reads is what the
// registry stores now, the system's and the reader's. That comes ahead of the PATH that the program started with. Thus
// a folder that the reader added since shows without a new start of the program. The code passes over a program in a
// folder that `notIn` names: the bash in System32, WSL's, and the python in WindowsApps, the Store's stand-in
//
// A tree uses a tool that its jobs need, and one that the reader added. It uses one whose `uses` names a file's ending,
// such as `*.lean`, or a file's name, such as `CMakeLists.txt`, that the tree's view saw in its read. The window
// requests the versions of only those
//
// The code stores the folders that the reader gave in toolchains.json in orior's own folder, by tool. Every job and
// terminal that the program starts has them at the front of its PATH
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
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../text/json_tree/json_tree.h"
#include "embed_dispatch_layout.h"
#include "toolchains_calls.h"

// the bytes of toolchains.json in the program (plugins_bundled.c, which the build writes)
const unsigned char *bundled_toolchains_json(void);
unsigned long long bundled_toolchains_json_size(void);

// the max folders a PATH contains as the program reads it, and the max bytes of a PATH
#define PATH_FOLDERS 512u

// A tool as the program finds it. Its `state` is `"env"`, `"tree"`, `"chosen"`, `"path"`, `"found"` or `"missing"`.
// Those mean: by its variable, the tree's environment's Python, in the folder that the reader gave, or on the PATH.
// Else in one of its usual install folders but not on the PATH, or not found. Also the program that the code found and
// its folder, where it found one
typedef struct
{
    const char *state;
    char program[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    int has_program;
} Found;

// every group, passed to `each`, in the order that the sheet and the command line list them. First come those of
// orior's tools as they first come, then those that the reader added (toolchains_added.c)
void toolchains_groups(const ToolchainsEachCfg *args);
// the reader's toolchain made of the JSON object at `tool`, added, with its id made from its name where it has none.
// Its group comes with it where the group is new, and its id goes into `id`, sized for NAME_MAX_LEN. 1, or 0 with
// why given (toolchains_added.c)
int toolchains_add(const ToolchainsErrMsgCfg *args);
// an empty group of the reader's, added. 1, or 0 with why given (toolchains_added.c)
int toolchains_add_group(const ToolchainsErrMsgNameCfg *args);
// a toolchain that the reader added, taken out, and the folder that they gave for it. 1, or 0 with why given
// (toolchains_added.c)
int toolchains_remove(const ToolchainsIdErrMsgCfg *args);
// an empty group of the reader's, taken out. 1, or 0 with why given (toolchains_added.c)
int toolchains_remove_group(const ToolchainsErrMsgNameCfg *args);
// the folder that the reader gave the program for tool `id`, into `folder`, sized for PATH_MAX_LEN. Returns 1, or 0
// where they gave none, or one past that room (toolchains_chosen.c)
int toolchains_on_choose(const ToolchainsIdFolderCfg *args);
// the program made to use `folder` for tool `id`, which must contain one of the tool's programs. The program that the
// code finds there goes into `program`. 1, or 0 with why given (toolchains_chosen.c)
int toolchains_choose(const ToolchainsIdCfg *args);
// the folder for tool `id` forgotten. 1, or 0 with why given (toolchains_chosen.c)
int toolchains_forget(const ToolchainsIdErrMsgCfg *args);
// each folder the reader gave, by tool, passed to `each`
void toolchains_toolchains_chosen_each(const ToolchainsContextCfg *args);
// whether the reader added the tool `id`
int toolchains_on_add(const ToolchainsIdFolderCfg *args);
// the folder of the executable found for tool `id`, found as toolchains_where finds it, into `folder`,
// sized for PATH_MAX_LEN. 1, or 0 where it finds none (toolchains_find.c)
int toolchains_found_folder(const ToolchainsIdFolderCfg *args);
// the executable that runs for tool `id` where the reader gave a folder for it, into `path`: 1, or 0 where none
int toolchains_chosen_program(const ToolchainsIdPathCfg *args);

// the max folders of the tree's own tools
#define TREE_TOOLS 2u

// a tool as the module's opening declares, and Python as the tree's environment has it first where the tree has one.
// Its folders found on `path`, `count` of them, go into `found` (toolchains_find.c)
void toolchains_find(const ToolchainsJsonCfg *args);
// every toolchain, as the program finds it now, written as the window reads it. Each has its version where the window
// requested one and `versions` asks for versions. It also says whether the tree uses it, as `seen` reports of a name or
// an ending that its view saw, given `context`. That is none where `seen` is NULL (toolchains_find.c)
void toolchains_check(const ToolchainsVersionsCfg *args);
// what tool `id` reports as its version, into `out`. That is the first line it writes with a dotted number in it, such
// as 13.3, which a copyright's years are not. 1, or 0 with why given (toolchains_find.c)
int toolchains_version(const ToolchainsIdErrMsgCfg *args);
// the shell line that installs tool `id` on this system. 1, or 0 with why given (toolchains_find.c)
int toolchains_setup_line(const ToolchainsIdErrMsgCfg *args);
// the install page of tool `id` for this system, opened in the browser, with its address into `out`. 1, or 0 with why
// given (toolchains_find.c)
int toolchains_open_install(const ToolchainsIdErrMsgCfg *args);
// The path of a program of tool `id` into `out`. The search finds the tool as the listing finds it. It reads the
// tool's setting, the folder the reader chose, the PATH, then the folders that toolchains.json names. `program` names
// a program beside the one found, as nvdisasm is beside nvcc, and NULL takes the one found. 1, or 0 with why given and
// how to give the folder (toolchains_find.c)
int toolchains_where(const ToolchainsIdProgramCfg *args);

struct ToolchainsJsonCfg
{
    const Json *json;
    unsigned int count;
    unsigned int tool;
    const char (*path_callback)[PATH_MAX_LEN];
    Found *found;
};

struct ToolchainsErrMsgCfg
{
    VerbaLinea *err_msg;
    unsigned int tool;
    const Json *supplied;
    char *id_out;
};

struct ToolchainsVersionsCfg
{
    int versions;
    int (*seen)(const EachTypeCfg *args);
    const void *context_read;
    VerbaLinea *out;
};

struct ToolchainsIdCfg
{
    const char *id;
    VerbaLinea *err_msg;
    const char *folder_read;
    char *program;
};

struct ToolchainsIdErrMsgCfg
{
    const char *id;
    VerbaLinea *err_msg;
    VerbaLinea *out;
};

struct ToolchainsIdProgramCfg
{
    const char *id;
    const char *program;
    VerbaLinea *out;
    VerbaLinea *err_msg;
};

struct ToolchainsErrMsgNameCfg
{
    VerbaLinea *err_msg;
    const char *name;
};

struct ToolchainsIdFolderCfg
{
    const char *id;
    char *folder;
};

struct ToolchainsContextCfg
{
    void *context;
    void (*each_callback)(const EachIdFolderCfg *args);
};

struct ToolchainsIdPathCfg
{
    const char *id;
    char *path;
};

struct ToolchainsEachCfg
{
    void (*each)(const EachGroupCfg *args);
    void *context;
};

typedef struct
{
    unsigned int (*manifest)(const ToolchainsJsonNodesMoreCfg *args);
} ToolchainsJsonNodesMoreNs;
EMBED_TABLE_LAYOUT(ToolchainsJsonNodesMoreNs, manifest);
EMBED_TABLE_STORAGE ToolchainsJsonNodesMoreNs toolchains_json_nodes_more EMBED_UNUSED = {
    .manifest = toolchains_manifest,
};

typedef struct
{
    unsigned int (*tool)(const ToolchainsJsonManifestCfg *args);
} ToolchainsJsonManifestNs;
EMBED_TABLE_LAYOUT(ToolchainsJsonManifestNs, tool);
EMBED_TABLE_STORAGE ToolchainsJsonManifestNs toolchains_json_manifest EMBED_UNUSED = {
    .tool = toolchains_tool,
};

typedef struct
{
    unsigned int (*for_system)(const ToolchainsJsonMapCfg *args);
} ToolchainsJsonMapNs;
EMBED_TABLE_LAYOUT(ToolchainsJsonMapNs, for_system);
EMBED_TABLE_STORAGE ToolchainsJsonMapNs toolchains_json_map EMBED_UNUSED = {
    .for_system = toolchains_for_system,
};

typedef struct
{
    int (*program_in)(const ToolchainsDirCfg *args);
} ToolchainsDirNs;
EMBED_TABLE_LAYOUT(ToolchainsDirNs, program_in);
EMBED_TABLE_STORAGE ToolchainsDirNs toolchains_dir EMBED_UNUSED = {
    .program_in = toolchains_program_in,
};

typedef struct
{
    int (*tool_program_in)(const ToolchainsJsonDirCfg *args);
} ToolchainsJsonDirNs;
EMBED_TABLE_LAYOUT(ToolchainsJsonDirNs, tool_program_in);
EMBED_TABLE_STORAGE ToolchainsJsonDirNs toolchains_json_dir EMBED_UNUSED = {
    .tool_program_in = toolchains_tool_program_in,
};

typedef struct
{
    unsigned int (*folders_get)(const ToolchainsCountCfg *args);
    unsigned int (*tree_tools)(const ToolchainsCountCfg *args);
    unsigned int (*path_folders)(const ToolchainsCountCfg *args);
    unsigned int (*system_path)(const ToolchainsCountCfg *args);
} ToolchainsCountNs;
EMBED_TABLE_LAYOUT(ToolchainsCountNs, folders_get, tree_tools, path_folders, system_path);
EMBED_TABLE_STORAGE ToolchainsCountNs toolchains_count EMBED_UNUSED = {
    .folders_get = toolchains_folders_get,
    .tree_tools = toolchains_tree_tools,
    .path_folders = toolchains_path_folders,
    .system_path = toolchains_system_path,
};

typedef struct
{
    void (*key_get)(const ToolchainsDirKeyCfg *args);
} ToolchainsDirKeyNs;
EMBED_TABLE_LAYOUT(ToolchainsDirKeyNs, key_get);
EMBED_TABLE_STORAGE ToolchainsDirKeyNs toolchains_dir_key EMBED_UNUSED = {
    .key_get = toolchains_key_get,
};

typedef struct
{
    void (*groups)(const ToolchainsEachCfg *args);
} ToolchainsEachNs;
EMBED_TABLE_LAYOUT(ToolchainsEachNs, groups);
EMBED_TABLE_STORAGE ToolchainsEachNs toolchains_each EMBED_UNUSED = {
    .groups = toolchains_groups,
};

typedef struct
{
    int (*add)(const ToolchainsErrMsgCfg *args);
} ToolchainsErrMsgNs;
EMBED_TABLE_LAYOUT(ToolchainsErrMsgNs, add);
EMBED_TABLE_STORAGE ToolchainsErrMsgNs toolchains_err_msg EMBED_UNUSED = {
    .add = toolchains_add,
};

typedef struct
{
    int (*add_group)(const ToolchainsErrMsgNameCfg *args);
    int (*remove_group)(const ToolchainsErrMsgNameCfg *args);
} ToolchainsErrMsgNameNs;
EMBED_TABLE_LAYOUT(ToolchainsErrMsgNameNs, add_group, remove_group);
EMBED_TABLE_STORAGE ToolchainsErrMsgNameNs toolchains_err_msg_name EMBED_UNUSED = {
    .add_group = toolchains_add_group,
    .remove_group = toolchains_remove_group,
};

typedef struct
{
    int (*remove)(const ToolchainsIdErrMsgCfg *args);
    int (*forget)(const ToolchainsIdErrMsgCfg *args);
    int (*version)(const ToolchainsIdErrMsgCfg *args);
    int (*setup_line)(const ToolchainsIdErrMsgCfg *args);
    int (*open_install)(const ToolchainsIdErrMsgCfg *args);
} ToolchainsIdErrMsgNs;
EMBED_TABLE_LAYOUT(ToolchainsIdErrMsgNs, remove, forget, version, setup_line, open_install);
EMBED_TABLE_STORAGE ToolchainsIdErrMsgNs toolchains_id_err_msg EMBED_UNUSED = {
    .remove = toolchains_remove,
    .forget = toolchains_forget,
    .version = toolchains_version,
    .setup_line = toolchains_setup_line,
    .open_install = toolchains_open_install,
};

typedef struct
{
    int (*where)(const ToolchainsIdProgramCfg *args);
} ToolchainsIdProgramNs;
EMBED_TABLE_LAYOUT(ToolchainsIdProgramNs, where);
EMBED_TABLE_STORAGE ToolchainsIdProgramNs toolchains_id_program EMBED_UNUSED = {
    .where = toolchains_where,
};

typedef struct
{
    int (*choose)(const ToolchainsIdFolderCfg *args);
    int (*add)(const ToolchainsIdFolderCfg *args);
    int (*found)(const ToolchainsIdFolderCfg *args);
} ToolchainsIdFolderNs;
EMBED_TABLE_LAYOUT(ToolchainsIdFolderNs, choose, add, found);
EMBED_TABLE_STORAGE ToolchainsIdFolderNs toolchains_id_folder EMBED_UNUSED = {
    .choose = toolchains_on_choose,
    .add = toolchains_on_add,
    .found = toolchains_found_folder,
};

typedef struct
{
    int (*choose)(const ToolchainsIdCfg *args);
} ToolchainsIdNs;
EMBED_TABLE_LAYOUT(ToolchainsIdNs, choose);
EMBED_TABLE_STORAGE ToolchainsIdNs toolchains_id EMBED_UNUSED = {
    .choose = toolchains_choose,
};

typedef struct
{
    void (*chosen_each)(const ToolchainsContextCfg *args);
} ToolchainsContextNs;
EMBED_TABLE_LAYOUT(ToolchainsContextNs, chosen_each);
EMBED_TABLE_STORAGE ToolchainsContextNs toolchains_context EMBED_UNUSED = {
    .chosen_each = toolchains_toolchains_chosen_each,
};

typedef struct
{
    int (*chosen_program)(const ToolchainsIdPathCfg *args);
} ToolchainsIdPathNs;
EMBED_TABLE_LAYOUT(ToolchainsIdPathNs, chosen_program);
EMBED_TABLE_STORAGE ToolchainsIdPathNs toolchains_id_path EMBED_UNUSED = {
    .chosen_program = toolchains_chosen_program,
};

typedef struct
{
    void (*set_tree)(const ToolchainsRootCfg *args);
} ToolchainsRootNs;
EMBED_TABLE_LAYOUT(ToolchainsRootNs, set_tree);
EMBED_TABLE_STORAGE ToolchainsRootNs toolchains_root EMBED_UNUSED = {
    .set_tree = toolchains_set_tree,
};

typedef struct
{
    void (*set_environment)(const ToolchainsEnvironmentCfg *args);
} ToolchainsEnvironmentNs;
EMBED_TABLE_LAYOUT(ToolchainsEnvironmentNs, set_environment);
EMBED_TABLE_STORAGE ToolchainsEnvironmentNs toolchains_environment_table EMBED_UNUSED = {
    .set_environment = toolchains_set_environment,
};

typedef struct
{
    int (*environment)(const ToolchainsCfg *args);
} ToolchainsNs;
EMBED_TABLE_LAYOUT(ToolchainsNs, environment);
EMBED_TABLE_STORAGE ToolchainsNs toolchains_table EMBED_UNUSED = {
    .environment = toolchains_environment,
};

typedef struct
{
    void (*run_path)(const ToolchainsCountPathCfg *args);
    void (*run_path_with)(const ToolchainsCountPathCfg *args);
} ToolchainsCountPathNs;
EMBED_TABLE_LAYOUT(ToolchainsCountPathNs, run_path, run_path_with);
EMBED_TABLE_STORAGE ToolchainsCountPathNs toolchains_count_path EMBED_UNUSED = {
    .run_path = toolchains_run_path,
    .run_path_with = toolchains_run_path_with,
};

typedef struct
{
    unsigned int (*folders_for)(const ToolchainsJsonCountCfg *args);
} ToolchainsJsonCountNs;
EMBED_TABLE_LAYOUT(ToolchainsJsonCountNs, folders_for);
EMBED_TABLE_STORAGE ToolchainsJsonCountNs toolchains_json_count EMBED_UNUSED = {
    .folders_for = toolchains_folders_for,
};

typedef struct
{
    int (*join)(const ToolchainsFolderCfg *args);
} ToolchainsFolderNs;
EMBED_TABLE_LAYOUT(ToolchainsFolderNs, join);
EMBED_TABLE_STORAGE ToolchainsFolderNs toolchains_folder EMBED_UNUSED = {
    .join = toolchains_join,
};

typedef struct
{
    int (*own)(const ToolchainsErrMsgFolderOnPathCfg *args);
} ToolchainsErrMsgFolderOnPathNs;
EMBED_TABLE_LAYOUT(ToolchainsErrMsgFolderOnPathNs, own);
EMBED_TABLE_STORAGE ToolchainsErrMsgFolderOnPathNs toolchains_err_msg_folder_on_path EMBED_UNUSED = {
    .own = toolchains_own,
};

typedef struct
{
    void (*find)(const ToolchainsJsonCfg *args);
} ToolchainsJsonNs;
EMBED_TABLE_LAYOUT(ToolchainsJsonNs, find);
EMBED_TABLE_STORAGE ToolchainsJsonNs toolchains_json EMBED_UNUSED = {
    .find = toolchains_find,
};

typedef struct
{
    void (*check)(const ToolchainsVersionsCfg *args);
} ToolchainsVersionsNs;
EMBED_TABLE_LAYOUT(ToolchainsVersionsNs, check);
EMBED_TABLE_STORAGE ToolchainsVersionsNs toolchains_versions EMBED_UNUSED = {
    .check = toolchains_check,
};

#endif
