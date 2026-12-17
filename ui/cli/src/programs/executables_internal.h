// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_internal.h: what the executables sources share. That is the types of build script, and a program that one
// makes. Also the readers of each type's text (executables_scan.c), the tree's scripts read (executables_read.c), and
// the facts of this machine that a job comes from (executables_jobs.c)
#ifndef EXECUTABLES_INTERNAL_H
#define EXECUTABLES_INTERNAL_H
#include "../../../../includes/executables/executables_calls.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/pool/pool.h"
#include "embed_dispatch_layout.h"
#include "executables.h"

// the types of build script read here, and none
enum
{
    CLI_TYPE_CARGO,
    CLI_TYPE_CMAKE,
    CLI_TYPE_MESON,
    CLI_TYPE_GO,
    CLI_TYPE_DOTNET,
    CLI_TYPE_ZIG,
    CLI_TYPE_PYINSTALLER,
    CLI_TYPE_NPM,
    CLI_TYPE_NONE
};

// the max programs that the tree's scripts make, the max names that one script gives, and the max bytes of a script
// read. Also how deep in the tree's folders the code looks for a build script
#define CLI_EXECUTABLES_MAX 1024u

#define CLI_EXECUTABLES_BYTES (1u << 22u)

#define CLI_EXECUTABLES_DEEP 5u

// the programs' places, put in the order of their scripts and then their names, with the programs where they are. That
// is none where the cellblock cannot meet them (executables_found.c)
void cli_executables_order(const CliExecutablesFoundCtx *args);

// A call found in a script's code: the text inside its parentheses
typedef struct
{
    const char *text;
    unsigned long long length;
} CliCall;

// the readers of a script's text. The first is a TOML value as text into `out`, sized for `capacity`
// (executables_cargo.c)
void cli_toml_value(const CliExecutablesLengthValueCtx *args);
// the binaries of the package that a Cargo.toml at `manifest` describes (executables_cargo.c)
void cli_cargo_bins(const CliExecutablesNamesCtx *args);
// a script's text with its comments taken out, into `out`, sized for `capacity` (executables_scan.c)
void cli_uncommented(const CliExecutablesTextCtx *args);
// the text inside each call of `command` in `code`, into `calls`, sized for `capacity`. Returns their count, or, where
// `calls` is NULL, the count of them all (executables_scan.c)
unsigned int cli_calls(const CliExecutablesCodeCtx *args);
// a script's text with its comments taken out, in a cell no longer than the text, NULL where the cells refuse it. The
// code gives the cell back to g_cli_executables_owner (executables_scan.c)
char *cli_uncommented_alloc(const CliExecutablesTextCtx *args);
// the calls of `command` in `code`, in a cell of their count into `*calls`. Returns their count, or 0 and NULL where
// `code` is NULL, holds none or the cells refuse it. The code gives the cell back to g_cli_executables_owner
// (executables_scan.c)
unsigned int cli_calls_alloc(const CliExecutablesCodeCommandCtx *args);
// the names that CMake's add_executable calls give (executables_scan.c)
void cli_cmake_targets(const CliExecutablesNamesTextCtx *args);
// the name that CMake's project() gives, into `out`, sized for CLI_NAME_MAX_LEN: 1, or 0 where it gives none
// (executables_scan.c)
int cli_cmake_project(const CliExecutablesTextOutCtx *args);
// the names that Meson's executables give, as for CMake (executables_scan.c)
void cli_meson_targets(const CliExecutablesNamesCtx *args);
// the name that Meson's project() gives, into `out`: 1, or 0 where it gives none (executables_scan.c)
int cli_meson_project(const CliExecutablesTextOutCtx *args);
// the package that a Go file's clause names (executables_scan_more.c)
int cli_go_package(const CliExecutablesTextOutCtx *args);
// the program that a .NET project builds (executables_scan_more.c)
int cli_dotnet_program(const CliExecutablesTextOutCtx *args);
// the string that a call sets its `key` to (executables_scan_more.c)
int cli_keyword(const CliExecutablesLengthCtx *args);
// the names that a build.zig's addExecutable calls give (executables_scan_more.c)
void cli_zig_exes(const CliExecutablesNamesCtx *args);
// the program that a PyInstaller spec freezes, and its path under the spec's folder (executables_scan_more.c)
int cli_spec_init(const CliExecutablesTextExeCtx *args);
// the bins of a package.json (executables_scan_more.c)
void cli_npm_bins(const CliExecutablesNamesTextModuleCtx *args);

// the max build scripts read, and the max folders still to look in
#define CLI_EXECUTABLES_SCRIPTS 4096u
#define CLI_EXECUTABLES_PENDING 4096u

// the main packages of the Go module whose go.mod is `module` and whose text is `text`, in order. Each has the name of
// its folder as `go build` takes it (executables_go.c)
void cli_go_mains(const CliExecutablesTextModuleCtx *args);
// the programs that can build a bin whose script is `script`, in the folder of its package, into `one`
// (executables_go.c)
void cli_npm_builders(const CliExecutablesFolderCtx *args);

// the job that builds `exe`, written in the catalog, titled `title`, with what it declares of itself. Returns 1, or 0
// where the catalog is full (executables_steps.c)
int cli_executables_job_begin(const CliExecutablesRootCtx *args);
// the job's steps put on it, each with SOURCE_DATE_EPOCH set. Then the program that it made runs as the job's `then`
// asks (executables_steps.c)
void cli_executables_steps(const CliExecutablesRootCtx *args);

// what the program `name` of the toolchain `tool` writes for `args`, `count` of them, run in `folder` where the caller
// gives one, into `run_result`. Returns 1 where it ends well. Else 0, with `name`, its first argument and what went
// wrong reported (executables.c)
int cli_executables_output(const CliExecutablesNameCtx *args);

// the program .NET's build made, from the last line it printed for the project `name`, into `out`, sized for
// CLI_PATH_MAX_LEN: 1, or 0 with why given (executables.c)
int cli_dotnet_artifact(const CliExecutablesNameOutErrMsgCtx *args);

// the file that a CMake build in `build` made for target `name` in configuration `config`, as the reply of CMake's file
// API names it, into `out`, sized for CLI_PATH_MAX_LEN. 1, or 0 with why given (executables_cmake.c)
int cli_cmake_artifact(const CliExecutablesNameOutCtx *args);
// the file that Meson's build in `build` made for executable `name`, as `meson introspect` names it, into `out`, sized
// for CLI_PATH_MAX_LEN. 1, or 0 with why given (executables_cmake.c)
int cli_meson_artifact(const CliExecutablesNameOutCtx *args);

// the warnings file that a PyInstaller build of the spec at `spec` wrote, read into a cell of its size given back to
// g_cli_executables_owner. Returns NULL where there is none or the cells refuse it. The spec's folder goes into
// `folder`, sized for CLI_PATH_MAX_LEN (executables_advice.c)
char *cli_pyinstaller_warn(const CliExecutablesSpecCtx *args);
// each module that the warnings file says PyInstaller did not find, passed to `each` with the text of the modules that
// import it, `A (top-level), B (delayed)` (executables_advice.c)
void cli_pyinstaller_missing(const CliExecutablesTextEachCtx *args);

struct CliExecutablesNameCtx
{
    const char *name;
    const char *folder;
    const char *tool;
    const char *const *request;
    unsigned int count;
    CliRunResult *run_result;
    VerbaLinea *err_msg;
};

struct CliExecutablesNameOutCtx
{
    const char *name;
    char *out;
    VerbaLinea *err_msg;
    const char *build;
    const char *config;
};

struct CliExecutablesCodeCtx
{
    const char *code;
    const char *command;
    CliCall *calls;
    unsigned int capacity_u32;
};

struct CliExecutablesNameOutErrMsgCtx
{
    const char *name;
    char *out;
    VerbaLinea *err_msg;
    const CliRunLines *lines;
};

struct CliExecutablesRootCtx
{
    const char *root;
    const CliExecutable *exe;
    const char *title;
    CliCatalog *catalog;
};

struct CliExecutablesLengthCtx
{
    unsigned long long length;
    char *out;
    const char *call;
    const char *key;
};

struct CliExecutablesLengthValueCtx
{
    unsigned long long length;
    const char *value;
    char *out;
    unsigned long long capacity;
};

struct CliExecutablesTextCtx
{
    const char *text;
    char *out;
    unsigned long long capacity;
    char quote;
};

struct CliExecutablesCodeCommandCtx
{
    const char *code;
    const char *command;
    CliCall **calls_pointer;
};

struct CliExecutablesNamesCtx
{
    CliNames *names;
    const char *text;
    const char *manifest;
};

struct CliExecutablesNamesTextCtx
{
    CliNames *names;
    const char *text;
    const char *project;
};

struct CliExecutablesTextOutCtx
{
    const char *text;
    char *out;
    const char *project;
};

struct CliExecutablesTextModuleCtx
{
    const char *text;
    const char *module_text;
    CliNames *mains;
};

struct CliExecutablesNamesTextModuleCtx
{
    CliNames *names;
    const char *text;
    int *module;
};

struct CliExecutablesFolderCtx
{
    const char *folder;
    const char *script;
    CliExecutable *one;
};

struct CliExecutablesTextEachCtx
{
    const char *text;
    void (*each_callback)(const CliEachModuleImportersCfg *args);
    void *context;
};

struct CliExecutablesTextExeCtx
{
    const char *text;
    char *exe_capacity;
    char *path_out;
};

struct CliExecutablesSpecCtx
{
    const char *spec;
    char *folder_out;
};

struct CliExecutablesCtx
{
    char character;
};

typedef struct
{
    void (*order)(const CliExecutablesFoundCtx *args);
    void (*read)(const CliExecutablesFoundCtx *args);
} CliExecutablesFoundNs;
EMBED_TABLE_LAYOUT(CliExecutablesFoundNs, order, read);
EMBED_TABLE_STORAGE CliExecutablesFoundNs cli_executables_found_internal EMBED_UNUSED = {
    .order = cli_executables_order,
    .read = cli_executables_read,
};

typedef struct
{
    void (*names_append)(const CliExecutablesNameNamesCtx *args);
} CliExecutablesNameNamesNs;
EMBED_TABLE_LAYOUT(CliExecutablesNameNamesNs, names_append);
EMBED_TABLE_STORAGE CliExecutablesNameNamesNs cli_executables_name_names_internal EMBED_UNUSED = {
    .names_append = cli_names_append,
};

typedef struct
{
    int (*vsenv)(void);
    unsigned int (*dotnet_installed)(const CliExecutablesSystemPositionsCtx *args);
    const char *(*unstarted)(const CliExecutablesRootCfg *args);
} CliExecutablesHostNs;
EMBED_TABLE_LAYOUT(CliExecutablesHostNs, vsenv, dotnet_installed, unstarted);
EMBED_TABLE_STORAGE CliExecutablesHostNs cli_executables_host EMBED_UNUSED = {
    .vsenv = cli_executables_vsenv,
    .dotnet_installed = cli_executables_dotnet_installed,
    .unstarted = cli_executables_unstarted,
};

typedef struct
{
    void (*toml_value)(const CliExecutablesLengthValueCtx *args);
} CliExecutablesLengthValueNs;
EMBED_TABLE_LAYOUT(CliExecutablesLengthValueNs, toml_value);
EMBED_TABLE_STORAGE CliExecutablesLengthValueNs cli_executables_length_value_internal EMBED_UNUSED = {
    .toml_value = cli_toml_value,
};

typedef struct
{
    void (*cargo_bins)(const CliExecutablesNamesCtx *args);
    void (*meson_targets)(const CliExecutablesNamesCtx *args);
    void (*zig_exes)(const CliExecutablesNamesCtx *args);
} CliExecutablesNamesNs;
EMBED_TABLE_LAYOUT(CliExecutablesNamesNs, cargo_bins, meson_targets, zig_exes);
EMBED_TABLE_STORAGE CliExecutablesNamesNs cli_executables_names_internal EMBED_UNUSED = {
    .cargo_bins = cli_cargo_bins,
    .meson_targets = cli_meson_targets,
    .zig_exes = cli_zig_exes,
};

typedef struct
{
    void (*uncommented)(const CliExecutablesTextCtx *args);
    char *(*uncommented_alloc)(const CliExecutablesTextCtx *args);
} CliExecutablesTextNs;
EMBED_TABLE_LAYOUT(CliExecutablesTextNs, uncommented, uncommented_alloc);
EMBED_TABLE_STORAGE CliExecutablesTextNs cli_executables_text_internal EMBED_UNUSED = {
    .uncommented = cli_uncommented,
    .uncommented_alloc = cli_uncommented_alloc,
};

typedef struct
{
    unsigned int (*calls)(const CliExecutablesCodeCtx *args);
} CliExecutablesCodeNs;
EMBED_TABLE_LAYOUT(CliExecutablesCodeNs, calls);
EMBED_TABLE_STORAGE CliExecutablesCodeNs cli_executables_code_internal EMBED_UNUSED = {
    .calls = cli_calls,
};

typedef struct
{
    unsigned int (*calls_alloc)(const CliExecutablesCodeCommandCtx *args);
} CliExecutablesCodeCommandNs;
EMBED_TABLE_LAYOUT(CliExecutablesCodeCommandNs, calls_alloc);
EMBED_TABLE_STORAGE CliExecutablesCodeCommandNs cli_executables_code_command_internal EMBED_UNUSED = {
    .calls_alloc = cli_calls_alloc,
};

typedef struct
{
    void (*cmake_targets)(const CliExecutablesNamesTextCtx *args);
} CliExecutablesNamesTextNs;
EMBED_TABLE_LAYOUT(CliExecutablesNamesTextNs, cmake_targets);
EMBED_TABLE_STORAGE CliExecutablesNamesTextNs cli_executables_names_text_internal EMBED_UNUSED = {
    .cmake_targets = cli_cmake_targets,
};

typedef struct
{
    int (*cmake_project)(const CliExecutablesTextOutCtx *args);
    int (*meson_project)(const CliExecutablesTextOutCtx *args);
    int (*go_package)(const CliExecutablesTextOutCtx *args);
    int (*dotnet_program)(const CliExecutablesTextOutCtx *args);
} CliExecutablesTextOutNs;
EMBED_TABLE_LAYOUT(CliExecutablesTextOutNs, cmake_project, meson_project, go_package, dotnet_program);
EMBED_TABLE_STORAGE CliExecutablesTextOutNs cli_executables_text_out_internal EMBED_UNUSED = {
    .cmake_project = cli_cmake_project,
    .meson_project = cli_meson_project,
    .go_package = cli_go_package,
    .dotnet_program = cli_dotnet_program,
};

typedef struct
{
    int (*keyword)(const CliExecutablesLengthCtx *args);
} CliExecutablesLengthNs;
EMBED_TABLE_LAYOUT(CliExecutablesLengthNs, keyword);
EMBED_TABLE_STORAGE CliExecutablesLengthNs cli_executables_length_internal EMBED_UNUSED = {
    .keyword = cli_keyword,
};

typedef struct
{
    int (*spec_init)(const CliExecutablesTextExeCtx *args);
} CliExecutablesTextExeNs;
EMBED_TABLE_LAYOUT(CliExecutablesTextExeNs, spec_init);
EMBED_TABLE_STORAGE CliExecutablesTextExeNs cli_executables_text_exe_internal EMBED_UNUSED = {
    .spec_init = cli_spec_init,
};

typedef struct
{
    void (*npm_bins)(const CliExecutablesNamesTextModuleCtx *args);
} CliExecutablesNamesTextModuleNs;
EMBED_TABLE_LAYOUT(CliExecutablesNamesTextModuleNs, npm_bins);
EMBED_TABLE_STORAGE CliExecutablesNamesTextModuleNs cli_executables_names_text_module_internal EMBED_UNUSED = {
    .npm_bins = cli_npm_bins,
};

typedef struct
{
    void (*walk)(const CliExecutablesWalkTopCtx *args);
} CliExecutablesWalkTopNs;
EMBED_TABLE_LAYOUT(CliExecutablesWalkTopNs, walk);
EMBED_TABLE_STORAGE CliExecutablesWalkTopNs cli_executables_walk_top_internal EMBED_UNUSED = {
    .walk = cli_executables_walk,
};

typedef struct
{
    int (*pending_append)(const CliExecutablesWalkCtx *args);
    int (*found_append)(const CliExecutablesWalkCtx *args);
    void (*walk_alloc)(const CliExecutablesWalkCtx *args);
    char *(*text_alloc)(const CliExecutablesWalkCtx *args);
} CliExecutablesWalkNs;
EMBED_TABLE_LAYOUT(CliExecutablesWalkNs, pending_append, found_append, walk_alloc, text_alloc);
EMBED_TABLE_STORAGE CliExecutablesWalkNs cli_executables_walk_internal EMBED_UNUSED = {
    .pending_append = cli_executables_pending_append,
    .found_append = cli_executables_found_append,
    .walk_alloc = cli_executables_walk_alloc,
    .text_alloc = cli_text_alloc,
};

typedef struct
{
    void (*go_mains)(const CliExecutablesTextModuleCtx *args);
} CliExecutablesTextModuleNs;
EMBED_TABLE_LAYOUT(CliExecutablesTextModuleNs, go_mains);
EMBED_TABLE_STORAGE CliExecutablesTextModuleNs cli_executables_text_module_internal EMBED_UNUSED = {
    .go_mains = cli_go_mains,
};

typedef struct
{
    void (*npm_builders)(const CliExecutablesFolderCtx *args);
} CliExecutablesFolderNs;
EMBED_TABLE_LAYOUT(CliExecutablesFolderNs, npm_builders);
EMBED_TABLE_STORAGE CliExecutablesFolderNs cli_executables_folder_internal EMBED_UNUSED = {
    .npm_builders = cli_npm_builders,
};

typedef struct
{
    void (*folder_get)(const CliExecutablesOutCtx *args);
    void (*build_folder)(const CliExecutablesOutCtx *args);
} CliExecutablesOutNs;
EMBED_TABLE_LAYOUT(CliExecutablesOutNs, folder_get, build_folder);
EMBED_TABLE_STORAGE CliExecutablesOutNs cli_executables_out_internal EMBED_UNUSED = {
    .folder_get = cli_folder_get,
    .build_folder = cli_build_folder,
};

typedef struct
{
    void (*go_host)(const CliExecutablesSystemCtx *args);
} CliExecutablesSystemNs;
EMBED_TABLE_LAYOUT(CliExecutablesSystemNs, go_host);
EMBED_TABLE_STORAGE CliExecutablesSystemNs cli_executables_system_internal EMBED_UNUSED = {
    .go_host = cli_go_host,
};

typedef struct
{
    const char *(*first)(const CliExecutablesKeyCtx *args);
} CliExecutablesKeyNs;
EMBED_TABLE_LAYOUT(CliExecutablesKeyNs, first);
EMBED_TABLE_STORAGE CliExecutablesKeyNs cli_executables_key_internal EMBED_UNUSED = {
    .first = cli_first,
};

typedef struct
{
    int (*job_begin)(const CliExecutablesRootCtx *args);
    void (*steps)(const CliExecutablesRootCtx *args);
} CliExecutablesRootNsTable;
EMBED_TABLE_LAYOUT(CliExecutablesRootNsTable, job_begin, steps);
EMBED_TABLE_STORAGE CliExecutablesRootNsTable cli_executables_root_internal EMBED_UNUSED = {
    .job_begin = cli_executables_job_begin,
    .steps = cli_executables_steps,
};

typedef struct
{
    int (*output)(const CliExecutablesNameCtx *args);
} CliExecutablesNameNs;
EMBED_TABLE_LAYOUT(CliExecutablesNameNs, output);
EMBED_TABLE_STORAGE CliExecutablesNameNs cli_executables_name_internal EMBED_UNUSED = {
    .output = cli_executables_output,
};

typedef struct
{
    int (*dotnet_artifact)(const CliExecutablesNameOutErrMsgCtx *args);
} CliExecutablesNameOutErrMsgNs;
EMBED_TABLE_LAYOUT(CliExecutablesNameOutErrMsgNs, dotnet_artifact);
EMBED_TABLE_STORAGE CliExecutablesNameOutErrMsgNs cli_executables_name_out_err_msg_internal EMBED_UNUSED = {
    .dotnet_artifact = cli_dotnet_artifact,
};

typedef struct
{
    int (*cmake_artifact)(const CliExecutablesNameOutCtx *args);
    int (*meson_artifact)(const CliExecutablesNameOutCtx *args);
} CliExecutablesNameOutNs;
EMBED_TABLE_LAYOUT(CliExecutablesNameOutNs, cmake_artifact, meson_artifact);
EMBED_TABLE_STORAGE CliExecutablesNameOutNs cli_executables_name_out_internal EMBED_UNUSED = {
    .cmake_artifact = cli_cmake_artifact,
    .meson_artifact = cli_meson_artifact,
};

typedef struct
{
    char *(*pyinstaller_warn)(const CliExecutablesSpecCtx *args);
} CliExecutablesSpecNs;
EMBED_TABLE_LAYOUT(CliExecutablesSpecNs, pyinstaller_warn);
EMBED_TABLE_STORAGE CliExecutablesSpecNs cli_executables_spec_internal EMBED_UNUSED = {
    .pyinstaller_warn = cli_pyinstaller_warn,
};

typedef struct
{
    void (*pyinstaller_missing)(const CliExecutablesTextEachCtx *args);
} CliExecutablesTextEachNs;
EMBED_TABLE_LAYOUT(CliExecutablesTextEachNs, pyinstaller_missing);
EMBED_TABLE_STORAGE CliExecutablesTextEachNs cli_executables_text_each_internal EMBED_UNUSED = {
    .pyinstaller_missing = cli_pyinstaller_missing,
};

#endif
