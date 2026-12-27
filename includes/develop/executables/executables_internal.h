// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_internal.h: what the executables sources share. That is the types of build script, and a program that one
// makes. Also the readers of each type's text (executables_scan.c), the tree's scripts read (executables_read.c), and
// the facts of this machine that a job comes from (executables_jobs.c)
#ifndef EXECUTABLES_INTERNAL_H
#define EXECUTABLES_INTERNAL_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/pool/pool.h"
#include "embed_dispatch_layout.h"
#include "executables.h"
#include "executables_calls.h"

// the types of build script read here, and none
enum
{
    TYPE_CARGO,
    TYPE_CMAKE,
    TYPE_MESON,
    TYPE_GO,
    TYPE_DOTNET,
    TYPE_ZIG,
    TYPE_PYINSTALLER,
    TYPE_NPM,
    TYPE_NONE
};

// the max programs that the tree's scripts make, the max names that one script gives, and the max bytes of a script
// read. Also how deep in the tree's folders the code looks for a build script
#define EXECUTABLES_MAX 1024u

#define EXECUTABLES_BYTES (1u << 22u)

#define EXECUTABLES_DEEP 5u

// the programs' places, put in the order of their scripts and then their names, with the programs where they are. That
// is none where the cellblock cannot meet them (executables_found.c)
void executables_order(const ExecutablesFoundCtx *args);

// A call found in a script's code: the text inside its parentheses
typedef struct
{
    const char *text;
    unsigned long long length;
} Call;

// the readers of a script's text. The first is a TOML value as text into `out`, sized for `capacity`
// (executables_cargo.c)
void executables_toml_value(const ExecutablesLengthValueCtx *args);
// the binaries of the package that a Cargo.toml at `manifest` describes (executables_cargo.c)
void executables_cargo_bins(const ExecutablesNamesCtx *args);
// a script's text with its comments taken out, into `out`, sized for `capacity` (executables_scan.c)
void executables_uncommented(const ExecutablesTextCtx *args);
// the text inside each call of `command` in `code`, into `calls`, sized for `capacity`. Returns their count, or, where
// `calls` is EMBED_NULL, the count of them all (executables_scan.c)
unsigned int executables_calls(const ExecutablesCodeCtx *args);
// a script's text with its comments taken out, in a cell no longer than the text, EMBED_NULL where the cells refuse it.
// The code gives the cell back to g_executables_owner (executables_scan.c)
char *executables_uncommented_alloc(const ExecutablesTextCtx *args);
// the calls of `command` in `code`, in a cell of their count into `*calls`. Returns their count, or 0 and EMBED_NULL
// where `code` is EMBED_NULL, holds none or the cells refuse it. The code gives the cell back to g_executables_owner
// (executables_scan.c)
unsigned int executables_calls_alloc(const ExecutablesCodeCommandCtx *args);
// the names that CMake's add_executable calls give (executables_scan.c)
void executables_cmake_targets(const ExecutablesNamesTextCtx *args);
// the name that CMake's project() gives, into `out`, sized for NAME_MAX_LEN: 1, or 0 where it gives none
// (executables_scan.c)
int executables_cmake_project(const ExecutablesTextOutCtx *args);
// the names that Meson's executables give, as for CMake (executables_scan.c)
void executables_meson_targets(const ExecutablesNamesCtx *args);
// the name that Meson's project() gives, into `out`: 1, or 0 where it gives none (executables_scan.c)
int executables_meson_project(const ExecutablesTextOutCtx *args);
// the package that a Go file's clause names (executables_scan_more.c)
int executables_go_package(const ExecutablesTextOutCtx *args);
// the program that a .NET project builds (executables_scan_more.c)
int executables_dotnet_program(const ExecutablesTextOutCtx *args);
// the string that a call sets its `key` to (executables_scan_more.c)
int executables_keyword(const ExecutablesLengthCtx *args);
// the names that a build.zig's addExecutable calls give (executables_scan_more.c)
void executables_zig_exes(const ExecutablesNamesCtx *args);
// the program that a PyInstaller spec freezes, and its path under the spec's folder (executables_scan_more.c)
int executables_spec_init(const ExecutablesTextExeCtx *args);
// the bins of a package.json (executables_scan_more.c)
void executables_npm_bins(const ExecutablesNamesTextModuleCtx *args);

// the max build scripts read, and the max folders still to look in
#define EXECUTABLES_SCRIPTS 4096u
#define EXECUTABLES_PENDING 4096u

// the main packages of the Go module whose go.mod is `module` and whose text is `text`, in order. Each has the name of
// its folder as `go build` takes it (executables_go.c)
void executables_go_mains(const ExecutablesTextModuleCtx *args);
// the programs that can build a bin whose script is `script`, in the folder of its package, into `one`
// (executables_go.c)
void executables_npm_builders(const ExecutablesFolderCtx *args);

// the job that builds `exe`, written in the catalog, titled `title`, with what it declares of itself. Returns 1, or 0
// where the catalog is full (executables_steps.c)
int executables_job_begin(const ExecutablesRootCtx *args);
// the job's steps put on it, each with SOURCE_DATE_EPOCH set. Then the program that it made runs as the job's `then`
// asks (executables_steps.c)
void executables_steps(const ExecutablesRootCtx *args);

// what the program `name` of the toolchain `tool` writes for `args`, `count` of them, run in `folder` where the caller
// gives one, into `run_result`. Returns 1 where it ends well. Else 0, with `name`, its first argument and what went
// wrong reported (executables.c)
int executables_output(const ExecutablesNameCtx *args);

// the program .NET's build made, from the last line it printed for the project `name`, into `out`, sized for
// PATH_MAX_LEN: 1, or 0 with why given (executables.c)
int executables_dotnet_artifact(const ExecutablesNameOutErrMsgCtx *args);

// the file that a CMake build in `build` made for target `name` in configuration `config`, as the reply of CMake's file
// API names it, into `out`, sized for PATH_MAX_LEN. 1, or 0 with why given (executables_cmake.c)
int executables_cmake_artifact(const ExecutablesNameOutCtx *args);
// the file that Meson's build in `build` made for executable `name`, as `meson introspect` names it, into `out`, sized
// for PATH_MAX_LEN. 1, or 0 with why given (executables_cmake.c)
int executables_meson_artifact(const ExecutablesNameOutCtx *args);

// the warnings file that a PyInstaller build of the spec at `spec` wrote, read into a cell of its size given back to
// g_executables_owner. Returns EMBED_NULL where there is none or the cells refuse it. The spec's folder goes into
// `folder`, sized for PATH_MAX_LEN (executables_advice.c)
char *executables_pyinstaller_warn(const ExecutablesSpecCtx *args);
// each module that the warnings file says PyInstaller did not find, passed to `each` with the text of the modules that
// import it, `A (top-level), B (delayed)` (executables_advice.c)
void executables_pyinstaller_missing(const ExecutablesTextEachCtx *args);

struct ExecutablesNameCtx
{
    const char *name;
    const char *folder;
    const char *tool;
    const char *const *request;
    unsigned int count;
    RunResult *run_result;
    VerbaLinea *err_msg;
};

struct ExecutablesNameOutCtx
{
    const char *name;
    char *out;
    VerbaLinea *err_msg;
    const char *build;
    const char *config;
};

struct ExecutablesCodeCtx
{
    const char *code;
    const char *command;
    Call *calls;
    unsigned int capacity_u32;
};

struct ExecutablesNameOutErrMsgCtx
{
    const char *name;
    char *out;
    VerbaLinea *err_msg;
    const RunLines *lines;
};

struct ExecutablesRootCtx
{
    const char *root;
    const Executable *exe;
    const char *title;
    Catalog *catalog;
};

struct ExecutablesLengthCtx
{
    unsigned long long length;
    char *out;
    const char *call;
    const char *key;
};

struct ExecutablesLengthValueCtx
{
    unsigned long long length;
    const char *value;
    char *out;
    unsigned long long capacity;
};

struct ExecutablesTextCtx
{
    const char *text;
    char *out;
    unsigned long long capacity;
    char quote;
};

struct ExecutablesCodeCommandCtx
{
    const char *code;
    const char *command;
    Call **calls_pointer;
};

struct ExecutablesNamesCtx
{
    Names *names;
    const char *text;
    const char *manifest;
};

struct ExecutablesNamesTextCtx
{
    Names *names;
    const char *text;
    const char *project;
};

struct ExecutablesTextOutCtx
{
    const char *text;
    char *out;
    const char *project;
};

struct ExecutablesTextModuleCtx
{
    const char *text;
    const char *module_text;
    Names *mains;
};

struct ExecutablesNamesTextModuleCtx
{
    Names *names;
    const char *text;
    int *module;
};

struct ExecutablesFolderCtx
{
    const char *folder;
    const char *script;
    Executable *one;
};

struct ExecutablesTextEachCtx
{
    const char *text;
    void (*each_callback)(const EachModuleImportersCfg *args);
    void *context;
};

struct ExecutablesTextExeCtx
{
    const char *text;
    char *exe_capacity;
    char *path_out;
};

struct ExecutablesSpecCtx
{
    const char *spec;
    char *folder_out;
};

struct ExecutablesExecutablesCtx
{
    char character;
};

typedef struct
{
    void (*order)(const ExecutablesFoundCtx *args);
    void (*read)(const ExecutablesFoundCtx *args);
} ExecutablesFoundNs;
EMBED_TABLE_LAYOUT(ExecutablesFoundNs, order, read);
EMBED_TABLE_STORAGE ExecutablesFoundNs executables_found_internal EMBED_UNUSED = {
    .order = executables_order,
    .read = executables_read,
};

typedef struct
{
    void (*names_append)(const ExecutablesNameNamesCtx *args);
} ExecutablesNameNamesNs;
EMBED_TABLE_LAYOUT(ExecutablesNameNamesNs, names_append);
EMBED_TABLE_STORAGE ExecutablesNameNamesNs executables_name_names_internal EMBED_UNUSED = {
    .names_append = executables_names_append,
};

typedef struct
{
    int (*vsenv)(void);
    unsigned int (*dotnet_installed)(const ExecutablesSystemPositionsCtx *args);
    const char *(*unstarted)(const ExecutablesRootCfg *args);
} ExecutablesHostNs;
EMBED_TABLE_LAYOUT(ExecutablesHostNs, vsenv, dotnet_installed, unstarted);
EMBED_TABLE_STORAGE ExecutablesHostNs executables_host EMBED_UNUSED = {
    .vsenv = executables_vsenv,
    .dotnet_installed = executables_dotnet_installed,
    .unstarted = executables_unstarted,
};

typedef struct
{
    void (*toml_value)(const ExecutablesLengthValueCtx *args);
} ExecutablesLengthValueNs;
EMBED_TABLE_LAYOUT(ExecutablesLengthValueNs, toml_value);
EMBED_TABLE_STORAGE ExecutablesLengthValueNs executables_length_value_internal EMBED_UNUSED = {
    .toml_value = executables_toml_value,
};

typedef struct
{
    void (*cargo_bins)(const ExecutablesNamesCtx *args);
    void (*meson_targets)(const ExecutablesNamesCtx *args);
    void (*zig_exes)(const ExecutablesNamesCtx *args);
} ExecutablesNamesNs;
EMBED_TABLE_LAYOUT(ExecutablesNamesNs, cargo_bins, meson_targets, zig_exes);
EMBED_TABLE_STORAGE ExecutablesNamesNs executables_names_internal EMBED_UNUSED = {
    .cargo_bins = executables_cargo_bins,
    .meson_targets = executables_meson_targets,
    .zig_exes = executables_zig_exes,
};

typedef struct
{
    void (*uncommented)(const ExecutablesTextCtx *args);
    char *(*uncommented_alloc)(const ExecutablesTextCtx *args);
} ExecutablesTextNs;
EMBED_TABLE_LAYOUT(ExecutablesTextNs, uncommented, uncommented_alloc);
EMBED_TABLE_STORAGE ExecutablesTextNs executables_text_internal EMBED_UNUSED = {
    .uncommented = executables_uncommented,
    .uncommented_alloc = executables_uncommented_alloc,
};

typedef struct
{
    unsigned int (*calls)(const ExecutablesCodeCtx *args);
} ExecutablesCodeNs;
EMBED_TABLE_LAYOUT(ExecutablesCodeNs, calls);
EMBED_TABLE_STORAGE ExecutablesCodeNs executables_code_internal EMBED_UNUSED = {
    .calls = executables_calls,
};

typedef struct
{
    unsigned int (*calls_alloc)(const ExecutablesCodeCommandCtx *args);
} ExecutablesCodeCommandNs;
EMBED_TABLE_LAYOUT(ExecutablesCodeCommandNs, calls_alloc);
EMBED_TABLE_STORAGE ExecutablesCodeCommandNs executables_code_command_internal EMBED_UNUSED = {
    .calls_alloc = executables_calls_alloc,
};

typedef struct
{
    void (*cmake_targets)(const ExecutablesNamesTextCtx *args);
} ExecutablesNamesTextNs;
EMBED_TABLE_LAYOUT(ExecutablesNamesTextNs, cmake_targets);
EMBED_TABLE_STORAGE ExecutablesNamesTextNs executables_names_text_internal EMBED_UNUSED = {
    .cmake_targets = executables_cmake_targets,
};

typedef struct
{
    int (*cmake_project)(const ExecutablesTextOutCtx *args);
    int (*meson_project)(const ExecutablesTextOutCtx *args);
    int (*go_package)(const ExecutablesTextOutCtx *args);
    int (*dotnet_program)(const ExecutablesTextOutCtx *args);
} ExecutablesTextOutNs;
EMBED_TABLE_LAYOUT(ExecutablesTextOutNs, cmake_project, meson_project, go_package, dotnet_program);
EMBED_TABLE_STORAGE ExecutablesTextOutNs executables_text_out_internal EMBED_UNUSED = {
    .cmake_project = executables_cmake_project,
    .meson_project = executables_meson_project,
    .go_package = executables_go_package,
    .dotnet_program = executables_dotnet_program,
};

typedef struct
{
    int (*keyword)(const ExecutablesLengthCtx *args);
} ExecutablesLengthNs;
EMBED_TABLE_LAYOUT(ExecutablesLengthNs, keyword);
EMBED_TABLE_STORAGE ExecutablesLengthNs executables_length_internal EMBED_UNUSED = {
    .keyword = executables_keyword,
};

typedef struct
{
    int (*spec_init)(const ExecutablesTextExeCtx *args);
} ExecutablesTextExeNs;
EMBED_TABLE_LAYOUT(ExecutablesTextExeNs, spec_init);
EMBED_TABLE_STORAGE ExecutablesTextExeNs executables_text_exe_internal EMBED_UNUSED = {
    .spec_init = executables_spec_init,
};

typedef struct
{
    void (*npm_bins)(const ExecutablesNamesTextModuleCtx *args);
} ExecutablesNamesTextModuleNs;
EMBED_TABLE_LAYOUT(ExecutablesNamesTextModuleNs, npm_bins);
EMBED_TABLE_STORAGE ExecutablesNamesTextModuleNs executables_names_text_module_internal EMBED_UNUSED = {
    .npm_bins = executables_npm_bins,
};

typedef struct
{
    void (*walk)(const ExecutablesWalkTopCtx *args);
} ExecutablesWalkTopNs;
EMBED_TABLE_LAYOUT(ExecutablesWalkTopNs, walk);
EMBED_TABLE_STORAGE ExecutablesWalkTopNs executables_walk_top_internal EMBED_UNUSED = {
    .walk = executables_walk,
};

typedef struct
{
    int (*pending_append)(const ExecutablesWalkCtx *args);
    int (*found_append)(const ExecutablesWalkCtx *args);
    void (*walk_alloc)(const ExecutablesWalkCtx *args);
    char *(*text_alloc)(const ExecutablesWalkCtx *args);
} ExecutablesWalkNs;
EMBED_TABLE_LAYOUT(ExecutablesWalkNs, pending_append, found_append, walk_alloc, text_alloc);
EMBED_TABLE_STORAGE ExecutablesWalkNs executables_walk_internal EMBED_UNUSED = {
    .pending_append = executables_pending_append,
    .found_append = executables_found_append,
    .walk_alloc = executables_walk_alloc,
    .text_alloc = executables_text_alloc,
};

typedef struct
{
    void (*go_mains)(const ExecutablesTextModuleCtx *args);
} ExecutablesTextModuleNs;
EMBED_TABLE_LAYOUT(ExecutablesTextModuleNs, go_mains);
EMBED_TABLE_STORAGE ExecutablesTextModuleNs executables_text_module_internal EMBED_UNUSED = {
    .go_mains = executables_go_mains,
};

typedef struct
{
    void (*npm_builders)(const ExecutablesFolderCtx *args);
} ExecutablesFolderNs;
EMBED_TABLE_LAYOUT(ExecutablesFolderNs, npm_builders);
EMBED_TABLE_STORAGE ExecutablesFolderNs executables_folder_internal EMBED_UNUSED = {
    .npm_builders = executables_npm_builders,
};

typedef struct
{
    void (*folder_get)(const ExecutablesOutCtx *args);
    void (*build_folder)(const ExecutablesOutCtx *args);
} ExecutablesOutNs;
EMBED_TABLE_LAYOUT(ExecutablesOutNs, folder_get, build_folder);
EMBED_TABLE_STORAGE ExecutablesOutNs executables_out_internal EMBED_UNUSED = {
    .folder_get = executables_folder_get,
    .build_folder = executables_build_folder,
};

typedef struct
{
    void (*go_host)(const ExecutablesSystemCtx *args);
} ExecutablesSystemNs;
EMBED_TABLE_LAYOUT(ExecutablesSystemNs, go_host);
EMBED_TABLE_STORAGE ExecutablesSystemNs executables_system_internal EMBED_UNUSED = {
    .go_host = executables_go_host,
};

typedef struct
{
    const char *(*first)(const ExecutablesKeyCtx *args);
} ExecutablesKeyNs;
EMBED_TABLE_LAYOUT(ExecutablesKeyNs, first);
EMBED_TABLE_STORAGE ExecutablesKeyNs executables_key_internal EMBED_UNUSED = {
    .first = executables_first,
};

typedef struct
{
    int (*job_begin)(const ExecutablesRootCtx *args);
    void (*steps)(const ExecutablesRootCtx *args);
} ExecutablesRootNsTable;
EMBED_TABLE_LAYOUT(ExecutablesRootNsTable, job_begin, steps);
EMBED_TABLE_STORAGE ExecutablesRootNsTable executables_root_internal EMBED_UNUSED = {
    .job_begin = executables_job_begin,
    .steps = executables_steps,
};

typedef struct
{
    int (*output)(const ExecutablesNameCtx *args);
} ExecutablesNameNs;
EMBED_TABLE_LAYOUT(ExecutablesNameNs, output);
EMBED_TABLE_STORAGE ExecutablesNameNs executables_name_internal EMBED_UNUSED = {
    .output = executables_output,
};

typedef struct
{
    int (*dotnet_artifact)(const ExecutablesNameOutErrMsgCtx *args);
} ExecutablesNameOutErrMsgNs;
EMBED_TABLE_LAYOUT(ExecutablesNameOutErrMsgNs, dotnet_artifact);
EMBED_TABLE_STORAGE ExecutablesNameOutErrMsgNs executables_name_out_err_msg_internal EMBED_UNUSED = {
    .dotnet_artifact = executables_dotnet_artifact,
};

typedef struct
{
    int (*cmake_artifact)(const ExecutablesNameOutCtx *args);
    int (*meson_artifact)(const ExecutablesNameOutCtx *args);
} ExecutablesNameOutNs;
EMBED_TABLE_LAYOUT(ExecutablesNameOutNs, cmake_artifact, meson_artifact);
EMBED_TABLE_STORAGE ExecutablesNameOutNs executables_name_out_internal EMBED_UNUSED = {
    .cmake_artifact = executables_cmake_artifact,
    .meson_artifact = executables_meson_artifact,
};

typedef struct
{
    char *(*pyinstaller_warn)(const ExecutablesSpecCtx *args);
} ExecutablesSpecNs;
EMBED_TABLE_LAYOUT(ExecutablesSpecNs, pyinstaller_warn);
EMBED_TABLE_STORAGE ExecutablesSpecNs executables_spec_internal EMBED_UNUSED = {
    .pyinstaller_warn = executables_pyinstaller_warn,
};

typedef struct
{
    void (*pyinstaller_missing)(const ExecutablesTextEachCtx *args);
} ExecutablesTextEachNs;
EMBED_TABLE_LAYOUT(ExecutablesTextEachNs, pyinstaller_missing);
EMBED_TABLE_STORAGE ExecutablesTextEachNs executables_text_each_internal EMBED_UNUSED = {
    .pyinstaller_missing = executables_pyinstaller_missing,
};

#endif
