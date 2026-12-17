// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compile_db.h: the compilation database that clangd reads, the build's own. The code help reads the compiler that the
// build uses, with its include folders and its defines. The reader writes no file of settings by hand.
//
// A tree that has its own database uses it. That is a compile_commands.json at its top or in its build/ folder, or the
// folder that a .clangd at its top names. Else each CMake project that impero configured gives its targets' sources
// from CMake's file API. That API answers for every generator, Visual Studio's among them, from the configuration
// configured last. Each Meson build gives the compile_commands.json that Meson writes. The code writes them together to
// build/orior/compile_commands.json.
//
// clangd queries each compiler that the database names, but not MSVC's cl, for its own headers and target
// (`--query-driver`). Where one is cl, clangd runs in Visual Studio's environment, as cl does. The code looks for the
// database again at max every two seconds. Where it changes, the code starts a clangd that runs again on it
// (compile_db.c, compile_db_look.c, compile_db_gather.c, compile_db_cmake.c, compile_db_flags.c, compile_db_program.c)
#ifndef COMPILE_DB_H
#define COMPILE_DB_H
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliCompileDbRootCfg CliCompileDbRootCfg;
typedef struct CliCompileDbRootPathCfg CliCompileDbRootPathCfg;
typedef struct CliCompileDbRootFileCfg CliCompileDbRootFileCfg;
typedef struct CliCompileDbRootDatabaseCfg CliCompileDbRootDatabaseCfg;
typedef struct CliCompileDbDatabaseCfg CliCompileDbDatabaseCfg;
typedef struct CliCompileDbCfg CliCompileDbCfg;

// where the code writes the database that it gathers from the tree's builds, from the tree's top. Also the max
// compilers that one database names
#define CLI_COMPILE_WRITTEN "build/orior/compile_commands.json"
#define CLI_COMPILERS 64u

// The database that clangd reads: the folder to give it where it is not one that clangd finds itself. Also the
// compilers it names, in order, each once. Also whether one of them is MSVC's cl
typedef struct
{
    char folder[CLI_PATH_MAX_LEN];
    int has_folder;
    char compiler[CLI_COMPILERS][CLI_PATH_MAX_LEN];
    unsigned int compilers;
    int msvc;
} CliDatabase;

// A program that a CMake or Meson build, which impero configured, makes from a source. That is the build tool, cmake or
// meson, the build's folder, the target's name, and the configuration. Also the program's path, and the source's
// compiler as GNU, Clang or MSVC
typedef struct
{
    char tool[16];
    char build[CLI_PATH_MAX_LEN];
    char target[CLI_NAME_MAX_LEN];
    char config[CLI_NAME_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    char compiler[CLI_NAME_MAX_LEN];
} CliProgram;

// Visual Studio's environment, as its vcvars64.bat sets it: each name and its value
typedef struct
{
    const char *name[1024];
    const char *value[1024];
    unsigned int count;
    char text[1u << 18u];
} CliVsEnvironment;

// the database of the tree at `root` into `database`, gathered and written where the tree's builds changed since the
// last look, at max every two seconds. Returns 1 where it changed since the last look at this tree, else 0
// (compile_db_look.c)
int cli_compile_db_refresh(const CliCompileDbRootDatabaseCfg *args);
// whether a compiler is MSVC's cl (compile_db_look.c)
int cli_compile_db_is_cl(const CliCompileDbCfg *args);
// the words that clangd starts with for a database, put after `words`. That is the folder that it gets, and the
// compilers that it may query for their headers and target, every one but cl (compile_db_look.c)
void cli_compile_db_words(const CliCompileDbDatabaseCfg *args);

// the program that a CMake or Meson build, which impero configured, makes from `file`, where one does, into `program`.
// That is from a configuration with debug information, Debug or RelWithDebInfo, or Meson's debug or debugoptimized,
// where impero configured one. Else it is from the one configured last. 1, or 0 where none does (compile_db_program.c)
int cli_compile_db_program_get(const CliCompileDbRootFileCfg *args);

// Visual Studio's environment for a program that runs as cl does, read once, from the newest Visual Studio with its C++
// tools that vswhere finds. Returns NULL off Windows or where vswhere finds none (windows_compile_db.c,
// posix_compile_db.c)
const CliVsEnvironment *cli_compile_db_vs_environment(void);

// the max parameters of a define read
#define CLI_DEFINE_PARAMS 32u

// One define that a branch inherits, as its `-D` word gives it: its name, and whether it takes arguments like a call.
// If so, its parameters' names, how many, and whether it takes the arguments past them, a `-D` word's `...`. Also its
// value, and the node that it goes to, its path from the tree's top, empty for the top's own. Each text stays valid
// while the code passes it on
typedef struct
{
    const char *name;
    int called;
    const char *param[CLI_DEFINE_PARAMS];
    unsigned int params;
    int rest;
    const char *value;
    const char *node;
} CliDefineInput;

typedef struct
{
    void *context;
    const CliDefineInput *define;
} CliDefineEachCfg;

// what the code passes each define that a branch inherits to
typedef void (*CliDefineEach)(const CliDefineEachCfg *args);
// each define that the file or folder at `path`, from the top of the tree at `root`, inherits from the tree's
// compilation database, passed to `each`. That is the top's, then each folder's down to its own. Thus a later one goes
// in place of an earlier one of the same name
//
// The code reads the database's entries again each time its file changes: each entry's `-D` and `/D` words. A define
// that every entry under a folder gives with the same value goes to that folder, the highest such. An entry's file
// keeps those that its folder does not give it. `each` runs inside a pass of the saved flags, and does not call a
// reader of the flags (compile_db_flags.c)
void cli_compile_db_defines_get(const CliCompileDbRootCfg *args);

// the types of an include folder or file, in the order that a compiler searches the folders. That is a folder that the
// compiler searches for an include in quotes alone (`-iquote`), a folder (`-I`, `/I`), and a system folder
// (`-isystem`). Also a folder searched last (`-idirafter`), and a file included before the first line (`-include`,
// `/FI`)
#define CLI_INCLUDE_QUOTE 0u
#define CLI_INCLUDE_FOLDER 1u
#define CLI_INCLUDE_SYSTEM 2u
#define CLI_INCLUDE_AFTER 3u
#define CLI_INCLUDE_FORCED 4u
// what the code passes each include folder or file to: its whole path with `/` slashes, a text that stays valid while
// `each` runs, and its type
typedef void (*CliIncludeEach)(const CliEachPathTypeCfg *args);
// each include folder and file of the file at `path`, from the top of the tree at `root`, from the tree's compilation
// database, passed to `each`. The folders come in the order that a compiler searches them, and then the files included
// before its first line. They are its own entry's. Else a file that no entry names takes those of the entry that shares
// the most of its folders.
//
// `each` runs inside a pass of the saved flags, and does not call a reader of the flags (compile_db_flags.c)
void cli_compile_db_includes_get(const CliCompileDbRootPathCfg *args);
// every include folder and file that the entries of the tree's compilation database name, passed to `each`, each
// once. `each` runs inside a pass of the saved flags, and does not call a reader of the flags (compile_db_flags.c)
void cli_compile_db_includes_all(const CliCompileDbRootPathCfg *args);

struct CliCompileDbRootCfg
{
    const char *root;
    const char *path;
    CliDefineEach each_define_each;
    void *context;
};

struct CliCompileDbRootPathCfg
{
    const char *root;
    const char *path;
    void *context;
    CliIncludeEach each;
};

struct CliCompileDbRootFileCfg
{
    const char *root;
    const char *file;
    CliProgram *program;
};

struct CliCompileDbRootDatabaseCfg
{
    const char *root;
    CliDatabase *database;
};

struct CliCompileDbDatabaseCfg
{
    const CliDatabase *database_read;
    CliWords *words;
};

struct CliCompileDbCfg
{
    const char *compiler;
};

typedef struct
{
    int (*refresh)(const CliCompileDbRootDatabaseCfg *args);
} CliCompileDbRootDatabaseNs;
EMBED_TABLE_LAYOUT(CliCompileDbRootDatabaseNs, refresh);
EMBED_TABLE_STORAGE CliCompileDbRootDatabaseNs cli_compile_db_root_database EMBED_UNUSED = {
    .refresh = cli_compile_db_refresh,
};

typedef struct
{
    int (*is_cl)(const CliCompileDbCfg *args);
} CliCompileDbNs;
EMBED_TABLE_LAYOUT(CliCompileDbNs, is_cl);
EMBED_TABLE_STORAGE CliCompileDbNs cli_compile_db_table EMBED_UNUSED = {
    .is_cl = cli_compile_db_is_cl,
};

typedef struct
{
    void (*words)(const CliCompileDbDatabaseCfg *args);
} CliCompileDbDatabaseNs;
EMBED_TABLE_LAYOUT(CliCompileDbDatabaseNs, words);
EMBED_TABLE_STORAGE CliCompileDbDatabaseNs cli_compile_db_database EMBED_UNUSED = {
    .words = cli_compile_db_words,
};

typedef struct
{
    int (*program_get)(const CliCompileDbRootFileCfg *args);
} CliCompileDbRootFileNs;
EMBED_TABLE_LAYOUT(CliCompileDbRootFileNs, program_get);
EMBED_TABLE_STORAGE CliCompileDbRootFileNs cli_compile_db_root_file EMBED_UNUSED = {
    .program_get = cli_compile_db_program_get,
};

typedef struct
{
    void (*defines_get)(const CliCompileDbRootCfg *args);
} CliCompileDbRootNs;
EMBED_TABLE_LAYOUT(CliCompileDbRootNs, defines_get);
EMBED_TABLE_STORAGE CliCompileDbRootNs cli_compile_db_root EMBED_UNUSED = {
    .defines_get = cli_compile_db_defines_get,
};

typedef struct
{
    void (*includes_get)(const CliCompileDbRootPathCfg *args);
    void (*includes_all)(const CliCompileDbRootPathCfg *args);
} CliCompileDbRootPathNs;
EMBED_TABLE_LAYOUT(CliCompileDbRootPathNs, includes_get, includes_all);
EMBED_TABLE_STORAGE CliCompileDbRootPathNs cli_compile_db_root_path EMBED_UNUSED = {
    .includes_get = cli_compile_db_includes_get,
    .includes_all = cli_compile_db_includes_all,
};

#endif
