// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_calls.h: the part of executables.h and executables_internal.h that the platform and the shared headers
// under includes/ use. The module of the command line includes it too
#ifndef EXECUTABLES_CALLS_H
#define EXECUTABLES_CALLS_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/pool/pool.h"
#include "../../base/system_calls/query_calls.h"
#include "../../base/system_calls/system_calls.h"
#include "../../program/catalog/catalog_calls.h"
#include "../runner/runner_calls.h"
#include "embed_dispatch_layout.h"

typedef struct ExecutablesPathCfg ExecutablesPathCfg;
typedef struct ExecutablesRootCfg ExecutablesRootCfg;
typedef struct ExecutablesValuesCfg ExecutablesValuesCfg;
typedef struct ExecutablesErrMsgCfg ExecutablesErrMsgCfg;
typedef struct ExecutablesCfg ExecutablesCfg;
typedef struct ExecutablesTypeCfg ExecutablesTypeCfg;
typedef struct ExecutablesToolCfg ExecutablesToolCfg;
typedef struct ExecutablesVersionCfg ExecutablesVersionCfg;

// the program `name` of the toolchain `tool`, found where the toolchains window finds it, into `path`, sized for
// PATH_MAX_LEN: 1, or 0 with why given
int executables_program(const ExecutablesToolCfg *args);
// the version that `program --version` reports, as `v24.17.0` or `24.17.0`, its three numbers into `major`, `minor`
// and `patch`, where `patch` is not EMBED_NULL: 1, or 0 with why given
int executables_version_read(const ExecutablesVersionCfg *args);
// the C compiler and linker for the system and processor that the job's params choose. The call passes each variable
// and its value to `each`, where they are another machine's, for a build of the type named, "go" or "rust"
void executables_cross_env(const ExecutablesTypeCfg *args);
// whether this machine signs the programs its builds make
int executables_signs(void);
// the program the job `id`'s build made, found from the lines its steps printed, into `path`, sized for
// PATH_MAX_LEN: 1, or 0 with why given
int executables_init(const ExecutablesPathCfg *args);
// what the reader learns after a build. Each call passes each line to `sink`.
//
// what the build's lines report of the program
void executables_built_advice(const ExecutablesRootCfg *args);
// how the program compares with the one built at the tree's last commit
void executables_compare_build(const ExecutablesCfg *args);
// what a signing reported
void executables_signature_print(const ExecutablesCfg *args);
// what a run of the program reported
void executables_run_result_advice(const ExecutablesRootCfg *args);
// what a build that failed reported
void executables_advice(const ExecutablesRootCfg *args);
// the commands that sign the program `file`, each into `commands` with its line into `displayed`, sized for `capacity`:
// their count, or -1 with why given
int executables_sign_steps(const ExecutablesErrMsgCfg *args);
// the command that runs the program `file` the build made, with the PATH a program opened on its own gets where
// `system`, into `command`, with its line into `displayed`
void executables_run_command(const ExecutablesValuesCfg *args);

struct ExecutablesPathCfg
{
    char *path;
    VerbaLinea *err_msg;
    const Values *values;
    const char *root;
    const char *id;
    const RunLines *lines;
};

struct ExecutablesRootCfg
{
    const char *root;
    const char *id;
    const RunLines *lines;
    QuerySink sink;
    int has_code;
    long long code;
};

struct ExecutablesValuesCfg
{
    const Values *values;
    const char *root;
    const char *file;
    int system;
    Command *command;
    VerbaLinea *displayed_verba_linea_pointer;
};

struct ExecutablesErrMsgCfg
{
    VerbaLinea *err_msg;
    const char *file;
    Command *commands;
    char (*displayed)[PATH_MAX_LEN * 4u];
    unsigned int capacity;
};

struct ExecutablesCfg
{
    const char *root;
    const char *id;
    QuerySink sink;
    const char *file;
};

struct ExecutablesTypeCfg
{
    const char *type;
    const Values *values;
    void (*each)(const EachNameValueCfg *args);
    void *context;
};

struct ExecutablesToolCfg
{
    const char *tool;
    const char *name;
    char *path;
    VerbaLinea *err_msg;
};

struct ExecutablesVersionCfg
{
    const char *program;
    unsigned long long *major;
    unsigned long long *minor;
    VerbaLinea *err_msg;
    unsigned long long *patch;
};

typedef struct
{
    int (*program)(const ExecutablesToolCfg *args);
} ExecutablesToolNs;
EMBED_TABLE_LAYOUT(ExecutablesToolNs, program);
EMBED_TABLE_STORAGE ExecutablesToolNs executables_tool EMBED_UNUSED = {
    .program = executables_program,
};

typedef struct ExecutablesNameCtx ExecutablesNameCtx;
typedef struct ExecutablesNameOutCtx ExecutablesNameOutCtx;
typedef struct ExecutablesOutCtx ExecutablesOutCtx;
typedef struct ExecutablesCodeCtx ExecutablesCodeCtx;
typedef struct ExecutablesNameOutErrMsgCtx ExecutablesNameOutErrMsgCtx;
typedef struct ExecutablesRootCtx ExecutablesRootCtx;
typedef struct ExecutablesLengthCtx ExecutablesLengthCtx;
typedef struct ExecutablesNameNamesCtx ExecutablesNameNamesCtx;
typedef struct ExecutablesLengthTextCtx ExecutablesLengthTextCtx;
typedef struct ExecutablesLengthValueCtx ExecutablesLengthValueCtx;
typedef struct ExecutablesTextCtx ExecutablesTextCtx;
typedef struct ExecutablesCodeCommandCtx ExecutablesCodeCommandCtx;
typedef struct ExecutablesNamesCtx ExecutablesNamesCtx;
typedef struct ExecutablesNamesTextCtx ExecutablesNamesTextCtx;
typedef struct ExecutablesTextOutCtx ExecutablesTextOutCtx;
typedef struct ExecutablesNameOutFolderCtx ExecutablesNameOutFolderCtx;
typedef struct ExecutablesWalkCtx ExecutablesWalkCtx;
typedef struct ExecutablesWalkTopCtx ExecutablesWalkTopCtx;
typedef struct ExecutablesKeyCtx ExecutablesKeyCtx;
typedef struct ExecutablesTextModuleCtx ExecutablesTextModuleCtx;
typedef struct ExecutablesNamesTextModuleCtx ExecutablesNamesTextModuleCtx;
typedef struct ExecutablesFolderCtx ExecutablesFolderCtx;
typedef struct ExecutablesTextEachCtx ExecutablesTextEachCtx;
typedef struct ExecutablesTextExeCtx ExecutablesTextExeCtx;
typedef struct ExecutablesCapacityCtx ExecutablesCapacityCtx;
typedef struct ExecutablesFoundCtx ExecutablesFoundCtx;
typedef struct ExecutablesSystemCtx ExecutablesSystemCtx;
typedef struct ExecutablesSpecCtx ExecutablesSpecCtx;
typedef struct ExecutablesTextLengthCtx ExecutablesTextLengthCtx;
typedef struct ExecutablesSignCtx ExecutablesSignCtx;
typedef struct ExecutablesSystemPositionsCtx ExecutablesSystemPositionsCtx;
typedef struct ExecutablesExecutablesCtx ExecutablesExecutablesCtx;

#define EXECUTABLES_NAMES 256u

// One program that a build script makes: its type, its name, and the script's path. Also what its type needs beyond the
// name, in `detail`. That is a Go package's folder as `go build` takes it, or a bin's script by its path in the tree.
// Else it is the file that a spec freezes, by its path under the spec's folder. Also whether a build.zig takes the
// optimize option. Also a bin's builders, with the one that the code takes by default first, and whether its script is
// CommonJS
typedef struct
{
    unsigned int type;
    char name[NAME_MAX_LEN];
    char script[PATH_MAX_LEN];
    char detail[PATH_MAX_LEN];
    int optimize;
    const char *with[3];
    unsigned int withs;
    int commonjs;
} Executable;

// The programs found, `count` of them in a cell of `capacity` at their max. Also their places in the order of their
// scripts and then their names, a cell of their count. The code releases both through buf_release
typedef struct
{
    Executable *item;
    unsigned int count;
    unsigned int capacity;
    unsigned int *order;
} Executables;

// Names a script gives, each with a second text where its type has one: a Go main's package, a bin's script
typedef struct
{
    char name[EXECUTABLES_NAMES][NAME_MAX_LEN];
    char value[EXECUTABLES_NAMES][PATH_MAX_LEN];
    unsigned int count;
} Names;

// the type of build script a file's name is: TYPE_NONE where it is none
unsigned int executables_type_get(const ExecutablesNameOutFolderCtx *args);
// a name put after the names, with its second text, where the names contain it not already
void executables_names_append(const ExecutablesNameNamesCtx *args);

// The setting `signing.<key>` in settings.json in orior's own folder, trimmed, into `out`, sized for PATH_MAX_LEN.
// The settings say how the platform files sign the programs that a build makes. The result is 1, or 0 where the file
// has no value for the key, or an empty one. Then the line `text` printed through `sink` (executables_sign.c).
//
// `windows` is a certificate's thumbprint in the reader's store or the path of a .pfx file. The .pfx file's password
// comes from ORIOR_SIGN_PASSWORD and from no file. `timestamp` is the address of the time stamp server for a Windows
// signature. `macos` is the identity that codesign signs with, and `notarize` the keychain profile that notarytool
// sends the program with
int executables_signing(const ExecutablesSignCtx *args);
void executables_sign_print(const ExecutablesSignCtx *args);

// What each system answers of a build (windows_executables.c, posix_executables.c). First whether Meson sets Visual
// Studio's environment up itself. It does that where cl is on the PATH and nothing set cl's environment. Then the
// folders that .NET installs into for every user, written into `positions`, with their count. Then why the program a
// build made did not start, as its exit code says, or EMBED_NULL where the code says nothing of a start
int executables_vsenv(void);
unsigned int executables_dotnet_installed(const ExecutablesSystemPositionsCtx *args);
const char *executables_unstarted(const ExecutablesRootCfg *args);

// `*length` bytes from `*text` trimmed of whitespace at either end; and `length` bytes of `text` into `out`, sized for
// `capacity` (executables_scan.c)
void executables_scan_trim(const ExecutablesTextLengthCtx *args);
void executables_scan_copy(const ExecutablesLengthTextCtx *args);

// A walk of the tree's folders: those still to look in and their depths, the folder looked in, and what the walk found.
// All are in one cell, which executables_walk_alloc takes and buf_release releases
typedef struct
{
    char (*pending)[PATH_MAX_LEN];
    unsigned int *depth;
    unsigned int pending_count;
    unsigned int pending_capacity;
    const char *folder;
    unsigned int at_depth;
    char (*found)[PATH_MAX_LEN];
    unsigned int found_count;
    unsigned int found_capacity;
    int main;
} Walk;

// the `name` joined to `folder` into `out`, sized for PATH_MAX_LEN: 1, or 0 where it does not fit
// (executables_read.c)
int executables_join(const ExecutablesNameOutFolderCtx *args);
// whether a walk passes over a folder (executables_read.c)
int executables_pass(const ExecutablesNameOutFolderCtx *args);
// the folders that a walk has pending, looked through in turn from `top`, each entry passed to `each`. A folder whose
// entries set `main` goes after those found (executables_read.c)
void executables_walk(const ExecutablesWalkTopCtx *args);
// a folder put after those pending at `depth`, up to their max: 1, or 0 where it is past the max (executables_read.c)
int executables_pending_append(const ExecutablesWalkCtx *args);
// a path put after those found, up to their max: 1, or 0 where it is past the max (executables_read.c)
int executables_found_append(const ExecutablesWalkCtx *args);
// a walk's cell taken, with its capacities none where the cells refuse it (executables_read.c)
void executables_walk_alloc(const ExecutablesWalkCtx *args);
// every program that the tree's build scripts make, by script and then by name (executables_read.c)
void executables_read(const ExecutablesFoundCtx *args);

// the program's file name on this system, into `out`, sized for NAME_MAX_LEN (executables_jobs.c)
void executables_program_file(const ExecutablesNameOutFolderCtx *args);
// the script's folder in the tree, `"."` for the tree's own, into `out`, sized for PATH_MAX_LEN
// (executables_jobs.c)
void executables_folder_get(const ExecutablesOutCtx *args);
// the folder that a CMake or Meson project's build of each configuration goes in, before the configuration's name
// (executables_jobs.c)
void executables_build_folder(const ExecutablesOutCtx *args);
// this machine's system and processor by Go's names (executables_jobs.c)
void executables_go_host(const ExecutablesSystemCtx *args);
// the first value of `key`, or `fallback` where it has none (executables_jobs.c)
const char *executables_first(const ExecutablesKeyCtx *args);

// the text of the file at `path`, read whole into `bytes`, sized for `capacity`, ended by a 0. Returns 1, or 0 where
// the code could not read it (executables_read.c)
int executables_text_read(const ExecutablesCapacityCtx *args);
// the text of the file read whole into a cell of its size and a 0 after it, given back to g_executables_owner.
// Returns the cell, or EMBED_NULL where the code could not read it or the cells refuse it (executables_read.c)
char *executables_text_alloc(const ExecutablesWalkCtx *args);

struct ExecutablesOutCtx
{
    char *out;
    const char *root;
    const char *script;
    const char *tool;
};

struct ExecutablesNameNamesCtx
{
    const char *name;
    Names *names;
    unsigned long long length;
    const char *value;
};

struct ExecutablesLengthTextCtx
{
    unsigned long long length;
    const char *text;
    char *out;
    unsigned long long capacity;
};

struct ExecutablesNameOutFolderCtx
{
    const char *name;
    char *out;
    const char *folder;
};

struct ExecutablesWalkCtx
{
    Walk *walk;
    const char *path;
    unsigned int depth;
};

struct ExecutablesWalkTopCtx
{
    Walk *walk;
    const char *top;
    void (*each)(const EachNameIsFolderCfg *args);
};

struct ExecutablesKeyCtx
{
    const char *key;
    const Values *values;
    const char *fallback;
};

struct ExecutablesCapacityCtx
{
    unsigned long long capacity;
    const char *path;
    char *bytes;
};

struct ExecutablesFoundCtx
{
    Executables *found;
    const char *root;
};

struct ExecutablesSystemCtx
{
    const char **system;
    const char **processor;
};

struct ExecutablesTextLengthCtx
{
    const char **text_pointer;
    unsigned long long *length_pointer;
};

struct ExecutablesSystemPositionsCtx
{
    char (*positions)[PATH_MAX_LEN];
};

struct ExecutablesSignCtx
{
    QuerySink sink;
    const char *text;
    const char *key;
    char *out;
};

typedef struct
{
    unsigned int (*type_get)(const ExecutablesNameOutFolderCtx *args);
    int (*join)(const ExecutablesNameOutFolderCtx *args);
    int (*pass)(const ExecutablesNameOutFolderCtx *args);
    void (*program_file)(const ExecutablesNameOutFolderCtx *args);
} ExecutablesNameOutFolderNs;
EMBED_TABLE_LAYOUT(ExecutablesNameOutFolderNs, type_get, join, pass, program_file);
EMBED_TABLE_STORAGE ExecutablesNameOutFolderNs executables_name_out_folder_internal EMBED_UNUSED = {
    .type_get = executables_type_get,
    .join = executables_join,
    .pass = executables_pass,
    .program_file = executables_program_file,
};

typedef struct
{
    void (*scan_trim)(const ExecutablesTextLengthCtx *args);
} ExecutablesTextLengthNs;
EMBED_TABLE_LAYOUT(ExecutablesTextLengthNs, scan_trim);
EMBED_TABLE_STORAGE ExecutablesTextLengthNs executables_text_length_internal EMBED_UNUSED = {
    .scan_trim = executables_scan_trim,
};

typedef struct
{
    int (*signing)(const ExecutablesSignCtx *args);
    void (*print)(const ExecutablesSignCtx *args);
} ExecutablesSignNs;
EMBED_TABLE_LAYOUT(ExecutablesSignNs, signing, print);
EMBED_TABLE_STORAGE ExecutablesSignNs executables_sign_internal EMBED_UNUSED = {
    .signing = executables_signing,
    .print = executables_sign_print,
};

typedef struct
{
    void (*scan_copy)(const ExecutablesLengthTextCtx *args);
} ExecutablesLengthTextNs;
EMBED_TABLE_LAYOUT(ExecutablesLengthTextNs, scan_copy);
EMBED_TABLE_STORAGE ExecutablesLengthTextNs executables_length_text_internal EMBED_UNUSED = {
    .scan_copy = executables_scan_copy,
};

typedef struct
{
    int (*text_read)(const ExecutablesCapacityCtx *args);
} ExecutablesCapacityNs;
EMBED_TABLE_LAYOUT(ExecutablesCapacityNs, text_read);
EMBED_TABLE_STORAGE ExecutablesCapacityNs executables_capacity_internal EMBED_UNUSED = {
    .text_read = executables_text_read,
};

#endif
