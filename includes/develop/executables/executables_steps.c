// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// executables_steps.c: the job that builds a program from the scripts of the tree. It holds its declaration of itself,
// and its steps, each run with the build's own tool
#include "../../program/command_line/command_line_base_calls.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "executables_internal.h"

typedef struct
{
    Catalog *catalog;
    const char *text;
    const char *key;
    const char *value;
    const char *const *words;
    unsigned int count;
    const char *tool;
    const char *program;
    const char *root;
    const Executable *exe;
    char *out;
    const char *folder;
    const char *inner;
    int vsenv;
    const char *script;
    const char *runtime;
} ExecutablesStepsCtx;
// an argument written as it is
EMBED_INLINE void executables_lit(const ExecutablesStepsCtx *args)
{
    Catalog *catalog = args->catalog;
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_LIT, .a = args->text,
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
}

// an argument of the words listed, `count` of them, where the param `key`'s value is `value`
EMBED_INLINE void executables_when(const ExecutablesStepsCtx *args)
{
    Catalog *catalog = args->catalog;
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_WHEN, .a = args->key,
               .b = args->value, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(catalog_word_table.word_text, CatalogWordCfg, .catalog = catalog, .word_text = args->words[at]);
    }
}

// the words a build tool prints every command it runs by, where the build's trace is verbose
EMBED_INLINE void executables_verbose(const ExecutablesStepsCtx *args)
{
    EMBED_CALL(executables_when, ExecutablesStepsCtx, .catalog = args->catalog, .key = TRACE, .value = TRACE_VERBOSE,
               .words = args->words, .count = args->count);
}

// a step of the toolchain `tool`'s program `program`
EMBED_INLINE void steps_tool(const ExecutablesStepsCtx *args)
{
    Catalog *catalog = args->catalog;
    const char *program = args->program;
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = catalog, .program = PROGRAM_TOOL,
               .text = args->tool, .tool_program = program, .system = 0);
}

// the script's path in the tree into `out`, sized for PATH_MAX_LEN
EMBED_INLINE void script_get(const ExecutablesStepsCtx *args)
{
    const char *root = args->root;
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = root, .path = args->exe->script,
               .relative_out = args->out);
}

// `inner` under the script's folder, as a path in the tree, into `out`
EMBED_INLINE void under_folder(const ExecutablesStepsCtx *args)
{
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->folder, .other = ".", .cap = POOL_BYTES}))
    {
        mmgr_line_put(&line, args->folder);
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_put(&line, args->inner);
    mmgr_line_finish(&line);
}

int executables_job_begin(const ExecutablesRootCtx *args)
{
    char about_text[PATH_MAX_LEN * 4u];
    char script[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char build[PATH_MAX_LEN];
    EMBED_CALL(script_get, ExecutablesStepsCtx, .root = args->root, .exe = args->exe, .out = script);
    EMBED_CALL(executables_out_internal.folder_get, ExecutablesOutCtx, .root = args->root, .script = args->exe->script,
               .out = folder);
    VerbaLinea about = {about_text, EMBED_SIZEOF(about_text), 0ULL};
    if (args->exe->type == TYPE_CARGO)
    {
        command_line_message_put(&(MessageCfg){.id = "executables-steps.cargo-builds",
                                               .out = &about,
                                               .names = (const char *const[]){"name", "script"},
                                               .values = (const char *const[]){args->exe->name, script},
                                               .count = 2u});
    }
    else if ((args->exe->type == TYPE_CMAKE) || (args->exe->type == TYPE_MESON))
    {
        const int cmake = args->exe->type == TYPE_CMAKE;
        EMBED_CALL(executables_out_internal.build_folder, ExecutablesOutCtx, .root = args->root,
                   .script = args->exe->script, .tool = cmake ? "cmake" : "meson", .out = build);
        command_line_message_put(
            &(MessageCfg){.id = cmake ? "executables-steps.cmake-builds" : "executables-steps.meson-builds",
                          .out = &about,
                          .names = (const char *const[]){"script", "folder", "name"},
                          .values = (const char *const[]){script, build, args->exe->name},
                          .count = 3u});
    }
    else if (args->exe->type == TYPE_GO)
    {
        command_line_message_put(&(MessageCfg){
            .id = "executables-steps.go-builds",
            .out = &about,
            .names = (const char *const[]){"package", "script"},
            .values = (const char *const[]){(args->exe->detail[0] != '\0') ? args->exe->detail : ".", script},
            .count = 2u});
    }
    else if (args->exe->type == TYPE_DOTNET)
    {
        command_line_message_put(&(MessageCfg){.id = "executables-steps.dotnet-builds-configuration-chosen",
                                               .out = &about,
                                               .names = (const char *const[]){"script"},
                                               .values = (const char *const[]){script},
                                               .count = 1u});
    }
    else if (args->exe->type == TYPE_ZIG)
    {
        command_line_message_put(&(MessageCfg){.id = "executables-steps.zig-builds-into-zig",
                                               .out = &about,
                                               .names = (const char *const[]){"script", "name"},
                                               .values = (const char *const[]){script, args->exe->name},
                                               .count = 2u});
    }
    else if (args->exe->type == TYPE_PYINSTALLER)
    {
        char made[PATH_MAX_LEN];
        EMBED_CALL(under_folder, ExecutablesStepsCtx, .folder = folder, .inner = args->exe->detail, .out = made);
        command_line_message_put(&(MessageCfg){.id = "executables-steps.pyinstaller-run-project-s",
                                               .out = &about,
                                               .names = (const char *const[]){"script", "made"},
                                               .values = (const char *const[]){script, made},
                                               .count = 2u});
    }
    else if (args->exe->type == TYPE_NPM)
    {
        command_line_message_put(&(MessageCfg){.id = "executables-steps.npm-builds",
                                               .out = &about,
                                               .names = (const char *const[]){"name", "script"},
                                               .values = (const char *const[]){args->exe->name, script},
                                               .count = 2u});
    }
    mmgr_line_finish(&about);
    char id[PATH_MAX_LEN + NAME_MAX_LEN];
    VerbaLinea named = {id, EMBED_SIZEOF(id), 0ULL};
    mmgr_line_put(&named, "executable/");
    mmgr_line_put(&named, script);
    mmgr_line_ch(&named, ':');
    mmgr_line_put(&named, args->exe->name);
    mmgr_line_finish(&named);
    const unsigned int job =
        EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = args->catalog, .id = id, .group = "executable",
                   .title = args->title, .file = script, .about = about_text, .opens = "program");
    return job != CATALOG_NONE;
}

// the steps of a Cargo build
EMBED_INLINE void cargo_steps(const ExecutablesStepsCtx *args)
{
    Catalog *catalog = args->catalog;
    static const char *const s_vv[1] = {"-vv"};
    char remap[PATH_MAX_LEN * 2u];
    VerbaLinea line = {remap, EMBED_SIZEOF(remap), 0ULL};
    mmgr_line_put(&line, "build.rustflags=['--remap-path-prefix=");
    mmgr_line_put(&line, args->root);
    mmgr_line_put(&line, "=.']");
    mmgr_line_finish(&line);
    const char *const release[2] = {"--config", remap};
    EMBED_CALL(steps_tool, ExecutablesStepsCtx, .catalog = catalog, .tool = "rust", .program = "cargo");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_FOLDER,
               .a = args->folder, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "build");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "--bin");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = args->exe->name);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_FLAG,
               .a = "--profile", .b = "profile", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_FLAG_BUT,
               .a = "--target", .b = "target", .c = "this machine", .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_when, ExecutablesStepsCtx, .catalog = catalog, .key = "profile", .value = "release",
               .words = release, .count = 2u);
    EMBED_CALL(executables_verbose, ExecutablesStepsCtx, .catalog = catalog, .words = s_vv, .count = 1u);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_CROSS, .a = "rust",
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SOURCE_DATE,
               .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
}

// the steps of a CMake build. First the call requests the file API's query for its code model and toolchains, which the
// code help reads the build's compilers from. Then the configure and the build
EMBED_INLINE void cmake_steps(const ExecutablesStepsCtx *args)
{
    const char *root = args->root;
    Catalog *catalog = args->catalog;
    static const char *const s_log[1] = {"--log-level=VERBOSE"};
    static const char *const s_verbose[1] = {"--verbose"};
    static const char *const s_queries[3][2] = {{"make_directory", "/.cmake/api/v1/query"},
                                                {"touch", "/.cmake/api/v1/query/codemodel-v2"},
                                                {"touch", "/.cmake/api/v1/query/toolchains-v1"}};
    char build[PATH_MAX_LEN];
    EMBED_CALL(executables_out_internal.build_folder, ExecutablesOutCtx, .root = root, .script = args->exe->script,
               .tool = "cmake", .out = build);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(steps_tool, ExecutablesStepsCtx, .catalog = catalog, .tool = "cmake", .program = "cmake");
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "-E");
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = s_queries[at][0]);
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_AROUND,
                   .a = build, .b = "config", .c = s_queries[at][1], .d = EMBED_NULL, .separated = 0);
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SOURCE_DATE,
                   .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    }
    EMBED_CALL(steps_tool, ExecutablesStepsCtx, .catalog = catalog, .tool = "cmake", .program = "cmake");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "-S");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = args->folder);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "-B");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_AROUND, .a = build,
               .b = "config", .c = "", .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_AROUND,
               .a = "-DCMAKE_BUILD_TYPE=", .b = "config", .c = "", .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_verbose, ExecutablesStepsCtx, .catalog = catalog, .words = s_log, .count = 1u);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SOURCE_DATE,
               .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(steps_tool, ExecutablesStepsCtx, .catalog = catalog, .tool = "cmake", .program = "cmake");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "--build");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_AROUND, .a = build,
               .b = "config", .c = "", .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "--target");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = args->exe->name);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "--config");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_VALUE, .a = "config",
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_verbose, ExecutablesStepsCtx, .catalog = catalog, .words = s_verbose, .count = 1u);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SOURCE_DATE,
               .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
}

// the steps of a Meson build: its setup, and its compile, each without cl's folders where Meson sets up Visual
// Studio's environment itself
EMBED_INLINE void meson_steps(const ExecutablesStepsCtx *args)
{
    const char *root = args->root;
    Catalog *catalog = args->catalog;
    static const char *const s_verbose[1] = {"--verbose"};
    char build[PATH_MAX_LEN];
    EMBED_CALL(executables_out_internal.build_folder, ExecutablesOutCtx, .root = root, .script = args->exe->script,
               .tool = "meson", .out = build);
    EMBED_CALL(steps_tool, ExecutablesStepsCtx, .catalog = catalog, .tool = "meson", .program = "meson");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "setup");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "--reconfigure");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_AROUND, .a = build,
               .b = "buildtype", .c = "", .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = args->folder);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_AROUND,
               .a = "--buildtype=", .b = "buildtype", .c = "", .d = EMBED_NULL, .separated = 0);
    if (args->vsenv)
    {
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "--vsenv");
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_UNPATH, .a = "cl",
                   .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    }
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SOURCE_DATE,
               .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(steps_tool, ExecutablesStepsCtx, .catalog = catalog, .tool = "meson", .program = "meson");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "compile");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "-C");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_AROUND, .a = build,
               .b = "buildtype", .c = "", .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = args->exe->name);
    EMBED_CALL(executables_verbose, ExecutablesStepsCtx, .catalog = catalog, .words = s_verbose, .count = 1u);
    if (args->vsenv)
    {
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_UNPATH, .a = "cl",
                   .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    }
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SOURCE_DATE,
               .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
}

// the step of a Go build, into build/exe/<GOOS>-<GOARCH>/ under the tree's top folder
EMBED_INLINE void go_steps(const ExecutablesStepsCtx *args)
{
    Catalog *catalog = args->catalog;
    static const char *const s_verbose[2] = {"-v", "-x"};
    static const char s_out[] = "build/exe/{GOOS}-{GOARCH}/";
    EMBED_CALL(steps_tool, ExecutablesStepsCtx, .catalog = catalog, .tool = "go", .program = "go");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_ENV, .a = "GOOS",
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_ENV, .a = "GOARCH",
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_ENV_BUT,
               .a = "CGO_ENABLED", .b = "as Go chooses", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_CROSS, .a = "go",
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "build");
    char out[PATH_MAX_LEN];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->folder, .other = ".", .cap = POOL_BYTES}))
    {
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "-C");
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = args->folder);
        (void)EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = &line, .text = args->root,
                         .from = '\\', .to = '/');
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_put(&line, s_out);
    mmgr_line_finish(&line);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "-trimpath");
    EMBED_CALL(executables_verbose, ExecutablesStepsCtx, .catalog = catalog, .words = s_verbose, .count = 2u);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "-o");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_FORMAT, .a = out,
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog,
               .text = (args->exe->detail[0] != '\0') ? args->exe->detail : ".");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SOURCE_DATE,
               .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
}

// the step of a .NET build, a build of its files or a publish of one file with its native libraries inside it
EMBED_INLINE void dotnet_steps(const ExecutablesStepsCtx *args)
{
    Catalog *catalog = args->catalog;
    static const char *const s_build[1] = {"build"};
    static const char *const s_publish[1] = {"publish"};
    static const char *const s_ci[1] = {"-p:ContinuousIntegrationBuild=true"};
    static const char *const s_detailed[2] = {"-v", "detailed"};
    const char *const one_file[6] = {"-r",
                                     args->runtime,
                                     "--self-contained",
                                     "true",
                                     "-p:PublishSingleFile=true",
                                     "-p:IncludeNativeLibrariesForSelfExtract=true"};
    EMBED_CALL(steps_tool, ExecutablesStepsCtx, .catalog = catalog, .tool = "dotnet", .program = "dotnet");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SET,
               .a = "DOTNET_CLI_TELEMETRY_OPTOUT", .b = "1", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SET,
               .a = "DOTNET_NOLOGO", .b = "1", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_when, ExecutablesStepsCtx, .catalog = catalog, .key = "output", .value = "files",
               .words = s_build, .count = 1u);
    EMBED_CALL(executables_when, ExecutablesStepsCtx, .catalog = catalog, .key = "output", .value = "one file",
               .words = s_publish, .count = 1u);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = args->script);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "-c");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_VALUE,
               .a = "configuration", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_when, ExecutablesStepsCtx, .catalog = catalog, .key = "output", .value = "one file",
               .words = one_file, .count = 6u);
    EMBED_CALL(executables_when, ExecutablesStepsCtx, .catalog = catalog, .key = "configuration", .value = "Release",
               .words = s_ci, .count = 1u);
    EMBED_CALL(executables_verbose, ExecutablesStepsCtx, .catalog = catalog, .words = s_detailed, .count = 2u);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SOURCE_DATE,
               .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
}

// the steps of a Node bin's build, by the one that the job's `with` names. That is Node's own single executable, run as
// orior's own `sea`, or bun build --compile, or deno compile
EMBED_INLINE void npm_steps(const ExecutablesStepsCtx *args)
{
    Catalog *catalog = args->catalog;
    static const char *const s_debug[1] = {"--log-level=debug"};
    char out[PATH_MAX_LEN];
    VerbaLinea line = {out, EMBED_SIZEOF(out), 0ULL};
    mmgr_line_put(&line, "build/exe/");
    mmgr_line_put(&line, args->exe->name);
    mmgr_line_finish(&line);
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = catalog, .program = PROGRAM_ORIOR,
               .text = EMBED_NULL, .tool_program = EMBED_NULL, .system = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_ONLY, .a = "with",
               .b = "node", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "sea");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = args->exe->detail);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = out);
    if (!args->exe->commonjs)
    {
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "module");
    }
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SOURCE_DATE,
               .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(steps_tool, ExecutablesStepsCtx, .catalog = catalog, .tool = "bun", .program = "bun");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_ONLY, .a = "with",
               .b = "bun", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "build");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "--compile");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = args->exe->detail);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "--outfile");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = out);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SOURCE_DATE,
               .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(steps_tool, ExecutablesStepsCtx, .catalog = catalog, .tool = "deno", .program = "deno");
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_ONLY, .a = "with",
               .b = "deno", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "compile");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "-A");
    if (args->exe->commonjs)
    {
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "--unstable-detect-cjs");
    }
    EMBED_CALL(executables_verbose, ExecutablesStepsCtx, .catalog = catalog, .words = s_debug, .count = 1u);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = "--output");
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = out);
    EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = catalog, .text = args->exe->detail);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_SOURCE_DATE,
               .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
}

void executables_steps(const ExecutablesRootCtx *args)
{
    static const char *const s_zig_verbose[1] = {"--verbose"};
    static const char *const s_pyinstaller_verbose[2] = {"--log-level", "DEBUG"};
    char script[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    EMBED_CALL(script_get, ExecutablesStepsCtx, .root = args->root, .exe = args->exe, .out = script);
    EMBED_CALL(executables_out_internal.folder_get, ExecutablesOutCtx, .root = args->root, .script = args->exe->script,
               .out = folder);
    switch (args->exe->type)
    {
    case TYPE_CARGO: {
        EMBED_CALL(cargo_steps, ExecutablesStepsCtx, .root = args->root, .exe = args->exe, .folder = folder,
                   .catalog = args->catalog);
        break;
    }
    case TYPE_CMAKE: {
        EMBED_CALL(cmake_steps, ExecutablesStepsCtx, .root = args->root, .exe = args->exe, .folder = folder,
                   .catalog = args->catalog);
        break;
    }
    case TYPE_MESON: {
        EMBED_CALL(meson_steps, ExecutablesStepsCtx, .root = args->root, .exe = args->exe, .folder = folder,
                   .vsenv = executables_host.vsenv(), .catalog = args->catalog);
        break;
    }
    case TYPE_GO: {
        EMBED_CALL(go_steps, ExecutablesStepsCtx, .root = args->root, .exe = args->exe, .folder = folder,
                   .catalog = args->catalog);
        break;
    }
    case TYPE_DOTNET: {
        EMBED_CALL(dotnet_steps, ExecutablesStepsCtx, .script = script, .catalog = args->catalog,
                   .runtime = system_facts()->dotnet_runtime);
        break;
    }
    case TYPE_ZIG: {
        EMBED_CALL(steps_tool, ExecutablesStepsCtx, .catalog = args->catalog, .tool = "zig", .program = "zig");
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = args->catalog, .text = "build");
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = args->catalog, .text = "--build-file");
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = args->catalog, .text = script);
        EMBED_CALL(executables_verbose, ExecutablesStepsCtx, .catalog = args->catalog, .words = s_zig_verbose,
                   .count = 1u);
        if (args->exe->optimize)
        {
            EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = args->catalog, .type_u32 = ARG_AROUND,
                       .a = "-Doptimize=", .b = "optimize", .c = "", .d = EMBED_NULL, .separated = 0);
        }
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = args->catalog, .type_u32 = ARG_SOURCE_DATE,
                   .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
        break;
    }
    case TYPE_PYINSTALLER: {
        char dist[PATH_MAX_LEN];
        char work[PATH_MAX_LEN];
        EMBED_CALL(under_folder, ExecutablesStepsCtx, .folder = folder, .inner = "dist", .out = dist);
        EMBED_CALL(under_folder, ExecutablesStepsCtx, .folder = folder, .inner = "build", .out = work);
        EMBED_CALL(steps_tool, ExecutablesStepsCtx, .catalog = args->catalog, .tool = "python", .program = "python");
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = args->catalog, .text = "-m");
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = args->catalog, .text = "PyInstaller");
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = args->catalog, .text = "--noconfirm");
        EMBED_CALL(executables_verbose, ExecutablesStepsCtx, .catalog = args->catalog, .words = s_pyinstaller_verbose,
                   .count = 2u);
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = args->catalog, .text = "--distpath");
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = args->catalog, .text = dist);
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = args->catalog, .text = "--workpath");
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = args->catalog, .text = work);
        EMBED_CALL(executables_lit, ExecutablesStepsCtx, .catalog = args->catalog, .text = script);
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = args->catalog, .type_u32 = ARG_SOURCE_DATE,
                   .a = EMBED_NULL, .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
        break;
    }
    case TYPE_NPM: {
        EMBED_CALL(npm_steps, ExecutablesStepsCtx, .exe = args->exe, .catalog = args->catalog);
        break;
    }
    default: {
        break;
    }
    }
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = args->catalog, .program = PROGRAM_CREATED,
               .text = EMBED_NULL, .tool_program = EMBED_NULL, .system = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = args->catalog, .type_u32 = ARG_ONLY,
               .a = "then", .b = "run", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = args->catalog, .program = PROGRAM_CREATED,
               .text = EMBED_NULL, .tool_program = EMBED_NULL, .system = 1);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = args->catalog, .type_u32 = ARG_ONLY,
               .a = "then", .b = "run as the system runs it", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
}
