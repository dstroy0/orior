// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_calls.h: the part of executables.h and executables_internal.h that the platform and the shared headers
// under includes/ use. The module of the command line includes it too
#ifndef EXECUTABLES_CALLS_H
#define EXECUTABLES_CALLS_H
#include "../callback_cfg/callback_cfg.h"
#include "../catalog/catalog_calls.h"
#include "../pool/pool.h"
#include "../runner/runner_calls.h"
#include "../system_calls/query_calls.h"
#include "../system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

typedef struct CliExecutablesPathCfg CliExecutablesPathCfg;
typedef struct CliExecutablesRootCfg CliExecutablesRootCfg;
typedef struct CliExecutablesValuesCfg CliExecutablesValuesCfg;
typedef struct CliExecutablesErrMsgCfg CliExecutablesErrMsgCfg;
typedef struct CliExecutablesCfg CliExecutablesCfg;
typedef struct CliExecutablesTypeCfg CliExecutablesTypeCfg;
typedef struct CliExecutablesToolCfg CliExecutablesToolCfg;
typedef struct CliExecutablesVersionCfg CliExecutablesVersionCfg;

// the program `name` of the toolchain `tool`, found where the toolchains window finds it, into `path`, sized for
// CLI_PATH_MAX_LEN: 1, or 0 with why given
int cli_executables_program(const CliExecutablesToolCfg *args);
// the version that `program --version` reports, as `v24.17.0` or `24.17.0`, its three numbers into `major`, `minor`
// and `patch`, where `patch` is not NULL: 1, or 0 with why given
int cli_executables_version_read(const CliExecutablesVersionCfg *args);
// the C compiler and linker for the system and processor that the job's params choose. The call passes each variable
// and its value to `each`, where they are another machine's, for a build of the type named, "go" or "rust"
void cli_executables_cross_env(const CliExecutablesTypeCfg *args);
// whether this machine signs the programs its builds make
int cli_executables_signs(void);
// the program the job `id`'s build made, found from the lines its steps printed, into `path`, sized for
// CLI_PATH_MAX_LEN: 1, or 0 with why given
int cli_executables_init(const CliExecutablesPathCfg *args);
// what the reader learns after a build. Each call passes each line to `sink`.
//
// what the build's lines report of the program
void cli_executables_built_advice(const CliExecutablesRootCfg *args);
// how the program compares with the one built at the tree's last commit
void cli_executables_compare_build(const CliExecutablesCfg *args);
// what a signing reported
void cli_executables_signature_print(const CliExecutablesCfg *args);
// what a run of the program reported
void cli_executables_run_result_advice(const CliExecutablesRootCfg *args);
// what a build that failed reported
void cli_executables_advice(const CliExecutablesRootCfg *args);
// the commands that sign the program `file`, each into `commands` with its line into `displayed`, sized for `capacity`:
// their count, or -1 with why given
int cli_executables_sign_steps(const CliExecutablesErrMsgCfg *args);
// the command that runs the program `file` the build made, with the PATH a program opened on its own gets where
// `system`, into `command`, with its line into `displayed`
void cli_executables_run_command(const CliExecutablesValuesCfg *args);

struct CliExecutablesPathCfg
{
    char *path;
    VerbaLinea *err_msg;
    const CliValues *values;
    const char *root;
    const char *id;
    const CliRunLines *lines;
};

struct CliExecutablesRootCfg
{
    const char *root;
    const char *id;
    const CliRunLines *lines;
    QuerySink sink;
    int has_code;
    long long code;
};

struct CliExecutablesValuesCfg
{
    const CliValues *values;
    const char *root;
    const char *file;
    int system;
    CliCommand *command;
    VerbaLinea *displayed_verba_linea_pointer;
};

struct CliExecutablesErrMsgCfg
{
    VerbaLinea *err_msg;
    const char *file;
    CliCommand *commands;
    char (*displayed)[CLI_PATH_MAX_LEN * 4u];
    unsigned int capacity;
};

struct CliExecutablesCfg
{
    const char *root;
    const char *id;
    QuerySink sink;
    const char *file;
};

struct CliExecutablesTypeCfg
{
    const char *type;
    const CliValues *values;
    void (*each)(const CliEachNameValueCfg *args);
    void *context;
};

struct CliExecutablesToolCfg
{
    const char *tool;
    const char *name;
    char *path;
    VerbaLinea *err_msg;
};

struct CliExecutablesVersionCfg
{
    const char *program;
    unsigned long long *major;
    unsigned long long *minor;
    VerbaLinea *err_msg;
    unsigned long long *patch;
};

typedef struct
{
    int (*program)(const CliExecutablesToolCfg *args);
} CliExecutablesToolNs;
EMBED_TABLE_LAYOUT(CliExecutablesToolNs, program);
EMBED_TABLE_STORAGE CliExecutablesToolNs cli_executables_tool EMBED_UNUSED = {
    .program = cli_executables_program,
};

typedef struct CliExecutablesNameCtx CliExecutablesNameCtx;
typedef struct CliExecutablesNameOutCtx CliExecutablesNameOutCtx;
typedef struct CliExecutablesOutCtx CliExecutablesOutCtx;
typedef struct CliExecutablesCodeCtx CliExecutablesCodeCtx;
typedef struct CliExecutablesNameOutErrMsgCtx CliExecutablesNameOutErrMsgCtx;
typedef struct CliExecutablesRootCtx CliExecutablesRootCtx;
typedef struct CliExecutablesLengthCtx CliExecutablesLengthCtx;
typedef struct CliExecutablesNameNamesCtx CliExecutablesNameNamesCtx;
typedef struct CliExecutablesLengthTextCtx CliExecutablesLengthTextCtx;
typedef struct CliExecutablesLengthValueCtx CliExecutablesLengthValueCtx;
typedef struct CliExecutablesTextCtx CliExecutablesTextCtx;
typedef struct CliExecutablesCodeCommandCtx CliExecutablesCodeCommandCtx;
typedef struct CliExecutablesNamesCtx CliExecutablesNamesCtx;
typedef struct CliExecutablesNamesTextCtx CliExecutablesNamesTextCtx;
typedef struct CliExecutablesTextOutCtx CliExecutablesTextOutCtx;
typedef struct CliExecutablesNameOutFolderCtx CliExecutablesNameOutFolderCtx;
typedef struct CliExecutablesWalkCtx CliExecutablesWalkCtx;
typedef struct CliExecutablesWalkTopCtx CliExecutablesWalkTopCtx;
typedef struct CliExecutablesKeyCtx CliExecutablesKeyCtx;
typedef struct CliExecutablesTextModuleCtx CliExecutablesTextModuleCtx;
typedef struct CliExecutablesNamesTextModuleCtx CliExecutablesNamesTextModuleCtx;
typedef struct CliExecutablesFolderCtx CliExecutablesFolderCtx;
typedef struct CliExecutablesTextEachCtx CliExecutablesTextEachCtx;
typedef struct CliExecutablesTextExeCtx CliExecutablesTextExeCtx;
typedef struct CliExecutablesCapacityCtx CliExecutablesCapacityCtx;
typedef struct CliExecutablesFoundCtx CliExecutablesFoundCtx;
typedef struct CliExecutablesSystemCtx CliExecutablesSystemCtx;
typedef struct CliExecutablesSpecCtx CliExecutablesSpecCtx;
typedef struct CliExecutablesTextLengthCtx CliExecutablesTextLengthCtx;
typedef struct CliExecutablesSignCtx CliExecutablesSignCtx;
typedef struct CliExecutablesSystemPositionsCtx CliExecutablesSystemPositionsCtx;
typedef struct CliExecutablesCtx CliExecutablesCtx;

#define CLI_EXECUTABLES_NAMES 256u

// One program that a build script makes: its type, its name, and the script's path. Also what its type needs beyond the
// name, in `detail`. That is a Go package's folder as `go build` takes it, or a bin's script by its path in the tree.
// Else it is the file that a spec freezes, by its path under the spec's folder. Also whether a build.zig takes the
// optimize option. Also a bin's builders, with the one that the code takes by default first, and whether its script is
// CommonJS
typedef struct
{
    unsigned int type;
    char name[CLI_NAME_MAX_LEN];
    char script[CLI_PATH_MAX_LEN];
    char detail[CLI_PATH_MAX_LEN];
    int optimize;
    const char *with[3];
    unsigned int withs;
    int commonjs;
} CliExecutable;

// The programs found, `count` of them in a cell of `capacity` at their max. Also their places in the order of their
// scripts and then their names, a cell of their count. The code releases both through buf_release
typedef struct
{
    CliExecutable *item;
    unsigned int count;
    unsigned int capacity;
    unsigned int *order;
} CliExecutables;

// Names a script gives, each with a second text where its type has one: a Go main's package, a bin's script
typedef struct
{
    char name[CLI_EXECUTABLES_NAMES][CLI_NAME_MAX_LEN];
    char value[CLI_EXECUTABLES_NAMES][CLI_PATH_MAX_LEN];
    unsigned int count;
} CliNames;

// the type of build script a file's name is: CLI_TYPE_NONE where it is none
unsigned int cli_executables_type_get(const CliExecutablesNameOutFolderCtx *args);
// a name put after the names, with its second text, where the names contain it not already
void cli_names_append(const CliExecutablesNameNamesCtx *args);

// The setting `signing.<key>` in settings.json in orior's own folder, trimmed, into `out`, sized for CLI_PATH_MAX_LEN.
// The settings say how the platform files sign the programs that a build makes. The result is 1, or 0 where the file
// has no value for the key, or an empty one. Then the line `text` printed through `sink` (executables_sign.c).
//
// `windows` is a certificate's thumbprint in the reader's store or the path of a .pfx file. The .pfx file's password
// comes from ORIOR_SIGN_PASSWORD and from no file. `timestamp` is the address of the time stamp server for a Windows
// signature. `macos` is the identity that codesign signs with, and `notarize` the keychain profile that notarytool
// sends the program with
int cli_executables_signing(const CliExecutablesSignCtx *args);
void cli_executables_sign_print(const CliExecutablesSignCtx *args);

// What each system answers of a build (windows_executables.c, posix_executables.c). First whether Meson sets Visual
// Studio's environment up itself. It does that where cl is on the PATH and nothing set cl's environment. Then the
// folders that .NET installs into for every user, written into `positions`, with their count. Then why the program a
// build made did not start, as its exit code says, or NULL where the code says nothing of a start
int cli_executables_vsenv(void);
unsigned int cli_executables_dotnet_installed(const CliExecutablesSystemPositionsCtx *args);
const char *cli_executables_unstarted(const CliExecutablesRootCfg *args);

// `*length` bytes from `*text` trimmed of whitespace at either end; and `length` bytes of `text` into `out`, sized for
// `capacity` (executables_scan.c)
void cli_scan_trim(const CliExecutablesTextLengthCtx *args);
void cli_scan_copy(const CliExecutablesLengthTextCtx *args);

// A walk of the tree's folders: those still to look in and their depths, the folder looked in, and what the walk found.
// All are in one cell, which cli_executables_walk_alloc takes and buf_release releases
typedef struct
{
    char (*pending)[CLI_PATH_MAX_LEN];
    unsigned int *depth;
    unsigned int pending_count;
    unsigned int pending_capacity;
    const char *folder;
    unsigned int at_depth;
    char (*found)[CLI_PATH_MAX_LEN];
    unsigned int found_count;
    unsigned int found_capacity;
    int main;
} CliWalk;

// the `name` joined to `folder` into `out`, sized for CLI_PATH_MAX_LEN: 1, or 0 where it does not fit
// (executables_read.c)
int cli_executables_join(const CliExecutablesNameOutFolderCtx *args);
// whether a walk passes over a folder (executables_read.c)
int cli_executables_pass(const CliExecutablesNameOutFolderCtx *args);
// the folders that a walk has pending, looked through in turn from `top`, each entry passed to `each`. A folder whose
// entries set `main` goes after those found (executables_read.c)
void cli_executables_walk(const CliExecutablesWalkTopCtx *args);
// a folder put after those pending at `depth`, up to their max: 1, or 0 where it is past the max (executables_read.c)
int cli_executables_pending_append(const CliExecutablesWalkCtx *args);
// a path put after those found, up to their max: 1, or 0 where it is past the max (executables_read.c)
int cli_executables_found_append(const CliExecutablesWalkCtx *args);
// a walk's cell taken, with its capacities none where the cells refuse it (executables_read.c)
void cli_executables_walk_alloc(const CliExecutablesWalkCtx *args);
// every program that the tree's build scripts make, by script and then by name (executables_read.c)
void cli_executables_read(const CliExecutablesFoundCtx *args);

// the program's file name on this system, into `out`, sized for CLI_NAME_MAX_LEN (executables_jobs.c)
void cli_program_file(const CliExecutablesNameOutFolderCtx *args);
// the script's folder in the tree, `"."` for the tree's own, into `out`, sized for CLI_PATH_MAX_LEN
// (executables_jobs.c)
void cli_folder_get(const CliExecutablesOutCtx *args);
// the folder that a CMake or Meson project's build of each configuration goes in, before the configuration's name
// (executables_jobs.c)
void cli_build_folder(const CliExecutablesOutCtx *args);
// this machine's system and processor by Go's names (executables_jobs.c)
void cli_go_host(const CliExecutablesSystemCtx *args);
// the first value of `key`, or `fallback` where it has none (executables_jobs.c)
const char *cli_first(const CliExecutablesKeyCtx *args);

// the text of the file at `path`, read whole into `bytes`, sized for `capacity`, ended by a 0. Returns 1, or 0 where
// the code could not read it (executables_read.c)
int cli_text_read(const CliExecutablesCapacityCtx *args);
// the text of the file read whole into a cell of its size and a 0 after it, given back to g_cli_executables_owner.
// Returns the cell, or NULL where the code could not read it or the cells refuse it (executables_read.c)
char *cli_text_alloc(const CliExecutablesWalkCtx *args);

struct CliExecutablesOutCtx
{
    char *out;
    const char *root;
    const char *script;
    const char *tool;
};

struct CliExecutablesNameNamesCtx
{
    const char *name;
    CliNames *names;
    unsigned long long length;
    const char *value;
};

struct CliExecutablesLengthTextCtx
{
    unsigned long long length;
    const char *text;
    char *out;
    unsigned long long capacity;
};

struct CliExecutablesNameOutFolderCtx
{
    const char *name;
    char *out;
    const char *folder;
};

struct CliExecutablesWalkCtx
{
    CliWalk *walk;
    const char *path;
    unsigned int depth;
};

struct CliExecutablesWalkTopCtx
{
    CliWalk *walk;
    const char *top;
    void (*each)(const CliEachNameIsFolderCfg *args);
};

struct CliExecutablesKeyCtx
{
    const char *key;
    const CliValues *values;
    const char *fallback;
};

struct CliExecutablesCapacityCtx
{
    unsigned long long capacity;
    const char *path;
    char *bytes;
};

struct CliExecutablesFoundCtx
{
    CliExecutables *found;
    const char *root;
};

struct CliExecutablesSystemCtx
{
    const char **system;
    const char **processor;
};

struct CliExecutablesTextLengthCtx
{
    const char **text_pointer;
    unsigned long long *length_pointer;
};

struct CliExecutablesSystemPositionsCtx
{
    char (*positions)[CLI_PATH_MAX_LEN];
};

struct CliExecutablesSignCtx
{
    QuerySink sink;
    const char *text;
    const char *key;
    char *out;
};

typedef struct
{
    unsigned int (*type_get)(const CliExecutablesNameOutFolderCtx *args);
    int (*join)(const CliExecutablesNameOutFolderCtx *args);
    int (*pass)(const CliExecutablesNameOutFolderCtx *args);
    void (*program_file)(const CliExecutablesNameOutFolderCtx *args);
} CliExecutablesNameOutFolderNs;
EMBED_TABLE_LAYOUT(CliExecutablesNameOutFolderNs, type_get, join, pass, program_file);
EMBED_TABLE_STORAGE CliExecutablesNameOutFolderNs cli_executables_name_out_folder_internal EMBED_UNUSED = {
    .type_get = cli_executables_type_get,
    .join = cli_executables_join,
    .pass = cli_executables_pass,
    .program_file = cli_program_file,
};

typedef struct
{
    void (*scan_trim)(const CliExecutablesTextLengthCtx *args);
} CliExecutablesTextLengthNs;
EMBED_TABLE_LAYOUT(CliExecutablesTextLengthNs, scan_trim);
EMBED_TABLE_STORAGE CliExecutablesTextLengthNs cli_executables_text_length_internal EMBED_UNUSED = {
    .scan_trim = cli_scan_trim,
};

typedef struct
{
    int (*signing)(const CliExecutablesSignCtx *args);
    void (*print)(const CliExecutablesSignCtx *args);
} CliExecutablesSignNs;
EMBED_TABLE_LAYOUT(CliExecutablesSignNs, signing, print);
EMBED_TABLE_STORAGE CliExecutablesSignNs cli_executables_sign_internal EMBED_UNUSED = {
    .signing = cli_executables_signing,
    .print = cli_executables_sign_print,
};

typedef struct
{
    void (*scan_copy)(const CliExecutablesLengthTextCtx *args);
} CliExecutablesLengthTextNs;
EMBED_TABLE_LAYOUT(CliExecutablesLengthTextNs, scan_copy);
EMBED_TABLE_STORAGE CliExecutablesLengthTextNs cli_executables_length_text_internal EMBED_UNUSED = {
    .scan_copy = cli_scan_copy,
};

typedef struct
{
    int (*text_read)(const CliExecutablesCapacityCtx *args);
} CliExecutablesCapacityNs;
EMBED_TABLE_LAYOUT(CliExecutablesCapacityNs, text_read);
EMBED_TABLE_STORAGE CliExecutablesCapacityNs cli_executables_capacity_internal EMBED_UNUSED = {
    .text_read = cli_text_read,
};

#endif
