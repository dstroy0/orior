// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_tree.h: what the tree's sources share. That is its stored branches, each with its declarations in a cell of
// its own. Also the ring of jobs that runs every read and write of them. Also whether a walk goes
#ifndef SYMBOLS_TREE_H
#define SYMBOLS_TREE_H
#include "embed_dispatch_layout.h"
#include "../../../../includes/code/symbols.h"

typedef struct CliSymbolsTreeBranchScratchCfg CliSymbolsTreeBranchScratchCfg;
typedef struct CliSymbolsTreeCountCfg CliSymbolsTreeCountCfg;
typedef struct CliSymbolsTreePathCfg CliSymbolsTreePathCfg;
typedef struct CliSymbolsTreeBranchPathCfg CliSymbolsTreeBranchPathCfg;
typedef struct CliSymbolsTreeCfg CliSymbolsTreeCfg;
typedef struct CliSymbolsTreeFileCfg CliSymbolsTreeFileCfg;
typedef struct CliSymbolsTreeAtCfg CliSymbolsTreeAtCfg;

// the max stored branches. Also what a branch's closest parent reads at the tree's top. Also what it reads where it is
// on a mount beside the tree, whose folders have no branch
#define CLI_BRANCHES_MAX 131072u
#define CLI_BRANCH_TOP CLI_BRANCHES_MAX
#define CLI_BRANCH_MOUNTED (CLI_BRANCHES_MAX + 1u)

// One declaration stored: its name among its file's cell, what it is among the same cell, and its line
typedef struct
{
    unsigned int name;
    unsigned int length;
    unsigned int type;
    unsigned int line;
} CliDeclaration;

// One stored branch, a file or the folder of one. That is a movable cell of its own that holds its declarations, then
// its path, then their names, reached only through the cells' guard. Also its bytes, its path's place in the cell,
// whether it is, and whether it is a folder. Then whether a walk read what it declares, and the stamp of the file as
// last seen, 0 until then. Also its count of declarations, whether a listing or a walk saw it, its closest parent, and
// how many branches are under a folder.
//
// The code uses a freed place again, and a branch keeps its place for as long as it exists
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned int bytes;
    unsigned int path;
    int used;
    int folder;
    int walked;
    unsigned long long written;
    unsigned int count;
    int seen;
    unsigned int parent;
    unsigned int below;
} CliTreeBranch;

// the folder that the tree reads, its top, written by a job of the tree as a tree opens (symbols.c)
extern char g_cli_tree_root[CLI_PATH_MAX_LEN];
// how many of the CLI_BRANCHES_MAX places the branches took (symbols_table.c)
extern unsigned int g_cli_branch_count;
// whether a walk goes (symbols.c)
extern embed_atomic_u32 g_cli_tree_walking;

// `run` with `context` run as one job of the tree, after the jobs pushed before it, and returned from as it ends.
// A job that runs a job of the tree runs it at once (symbols.c)
void cli_tree_run(void (*run)(void *context), void *context);

// the branch at the place `file`, read into `branch_out`. The caller runs in a job of the tree for this call and
// each below
// (symbols_table.c)
void cli_branch_read(const CliSymbolsTreeAtCfg *args);
// `branch` written at the place `file`
void cli_branch_write(const CliSymbolsTreeAtCfg *args);
// a cell for a reader to scan a file's cell in, sized for the largest stored, NULL where the cells cannot meet it. A
// reader scans its copy: a stored cell moves, and the guard is the only way to it
char *cli_branch_copy_alloc(void);
// a copy's path
const char *cli_branch_copy_path(const CliSymbolsTreeBranchScratchCfg *args);
// a copy's declarations
const CliDeclaration *cli_branch_copy_declarations(const CliSymbolsTreeBranchScratchCfg *args);
// a stored file's path, copied into `path`, sized for CLI_PATH_MAX_LEN
void cli_branch_path_read(const CliSymbolsTreeBranchPathCfg *args);
// a cell's bytes, counted toward the largest stored
void cli_branch_cell_count(const CliSymbolsTreeCfg *args);
// the branch of `path` found, joined where none is, with every folder down to it joined as it goes, a cell of its path
// alone. Its place, or CLI_BRANCHES_MAX where the table or the cells cannot meet it
unsigned int cli_branch_get(const CliSymbolsTreePathCfg *args);
// the place of a path's branch, CLI_BRANCHES_MAX where the tree stores none
unsigned int cli_branch_exists(const CliSymbolsTreePathCfg *args);
// a branch let go: its place taken out of the paths' table and its cell given back. Each folder over it left with
// nothing under it goes in turn
void cli_branch_leave(const CliSymbolsTreeFileCfg *args);
// the found files, how many and the bytes of their paths with their ends
void cli_branch_files_count(const CliSymbolsTreeCountCfg *args);
// every branch let go with the table's cells
void cli_tree_clear(void);

struct CliSymbolsTreeBranchScratchCfg
{
    const CliTreeBranch *branch;
    const char *scratch_read;
};

struct CliSymbolsTreeCountCfg
{
    unsigned int *count;
    unsigned long long *bytes_u64s;
};

struct CliSymbolsTreePathCfg
{
    const char *path;
    int folder;
};

struct CliSymbolsTreeBranchPathCfg
{
    const CliTreeBranch *branch;
    char *path_out;
};

struct CliSymbolsTreeCfg
{
    unsigned int bytes;
};

struct CliSymbolsTreeFileCfg
{
    unsigned int file;
};

struct CliSymbolsTreeAtCfg
{
    unsigned int file;
    CliTreeBranch *branch_out;
    const CliTreeBranch *branch;
};

typedef struct
{
    void (*branch_read)(const CliSymbolsTreeAtCfg *args);
    void (*branch_write)(const CliSymbolsTreeAtCfg *args);
} CliSymbolsTreeAtNs;
EMBED_TABLE_LAYOUT(CliSymbolsTreeAtNs, branch_read, branch_write);
EMBED_TABLE_STORAGE CliSymbolsTreeAtNs cli_symbols_tree_at EMBED_UNUSED = {
    .branch_read = cli_branch_read,
    .branch_write = cli_branch_write,
};

typedef struct
{
    const char *(*branch_copy_path)(const CliSymbolsTreeBranchScratchCfg *args);
    const CliDeclaration *(*branch_copy_declarations)(const CliSymbolsTreeBranchScratchCfg *args);
} CliSymbolsTreeBranchScratchNs;
EMBED_TABLE_LAYOUT(CliSymbolsTreeBranchScratchNs, branch_copy_path, branch_copy_declarations);
EMBED_TABLE_STORAGE CliSymbolsTreeBranchScratchNs cli_symbols_tree_branch_scratch EMBED_UNUSED = {
    .branch_copy_path = cli_branch_copy_path,
    .branch_copy_declarations = cli_branch_copy_declarations,
};

typedef struct
{
    void (*branch_path_read)(const CliSymbolsTreeBranchPathCfg *args);
} CliSymbolsTreeBranchPathNs;
EMBED_TABLE_LAYOUT(CliSymbolsTreeBranchPathNs, branch_path_read);
EMBED_TABLE_STORAGE CliSymbolsTreeBranchPathNs cli_symbols_tree_branch_path EMBED_UNUSED = {
    .branch_path_read = cli_branch_path_read,
};

typedef struct
{
    void (*branch_cell_count)(const CliSymbolsTreeCfg *args);
} CliSymbolsTreeNs;
EMBED_TABLE_LAYOUT(CliSymbolsTreeNs, branch_cell_count);
EMBED_TABLE_STORAGE CliSymbolsTreeNs cli_symbols_tree EMBED_UNUSED = {
    .branch_cell_count = cli_branch_cell_count,
};

typedef struct
{
    unsigned int (*branch_get)(const CliSymbolsTreePathCfg *args);
    unsigned int (*branch_exists)(const CliSymbolsTreePathCfg *args);
} CliSymbolsTreePathNs;
EMBED_TABLE_LAYOUT(CliSymbolsTreePathNs, branch_get, branch_exists);
EMBED_TABLE_STORAGE CliSymbolsTreePathNs cli_symbols_tree_path EMBED_UNUSED = {
    .branch_get = cli_branch_get,
    .branch_exists = cli_branch_exists,
};

typedef struct
{
    void (*branch_leave)(const CliSymbolsTreeFileCfg *args);
} CliSymbolsTreeFileNs;
EMBED_TABLE_LAYOUT(CliSymbolsTreeFileNs, branch_leave);
EMBED_TABLE_STORAGE CliSymbolsTreeFileNs cli_symbols_tree_file EMBED_UNUSED = {
    .branch_leave = cli_branch_leave,
};

typedef struct
{
    void (*branch_files_count)(const CliSymbolsTreeCountCfg *args);
} CliSymbolsTreeCountNs;
EMBED_TABLE_LAYOUT(CliSymbolsTreeCountNs, branch_files_count);
EMBED_TABLE_STORAGE CliSymbolsTreeCountNs cli_symbols_tree_count EMBED_UNUSED = {
    .branch_files_count = cli_branch_files_count,
};

#endif
