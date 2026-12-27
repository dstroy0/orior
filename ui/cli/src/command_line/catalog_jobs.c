// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// catalog_jobs.c: the driver's jobs, the runners, the page builders, the stage scripts and their pipelines, and the
// test suites. Also the whole catalog, read in the order that the engine's own steps run
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/text.h"
#include "catalog_internal.h"

// A reading's lists, in a cell that the read takes and gives back. That is the runs, parts and paths listed,
// the subjects, and the folders within them and their files. Also the folders of each depth collected. Each list is in
// a cell of its own with the size of what it contains
typedef struct
{
    CliPaths runs;
    CliEntries parts;
    CliPaths paths;
    CliEntries subjects;
    CliEntries inner;
    CliEntries files;
    CliEntries dirs[17];
} CliCatalogJobsWorkState;

typedef struct
{
    Catalog *catalog;
    const char *key;
    char (*list)[PATH_MAX_LEN];
    unsigned int count;
    int required;
    const char *root;
    const char *path;
    unsigned int *seen;
    const char *name;
    const char *under;
    unsigned int depth;
    CliCatalogJobsWorkState *jobs;
} CatalogJobsCtx;
// the arguments every run of the driver ends with
EMBED_INLINE void toolchains_set(const CatalogJobsCtx *args)
{
    Catalog *catalog = args->catalog;
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_VALUE, .a = "set",
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_WORDS, .a = "samples",
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
}

// a choice param of the runs listed
EMBED_INLINE void executables_choice(const CatalogJobsCtx *args)
{
    Catalog *catalog = args->catalog;
    const char *key = args->key;
    int required = args->required;
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = key, .type = "choice",
               .required = required);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = catalog, .choice = args->list[at]);
    }
}

// The cell tracker's driver as ingest, as a run of its parts, and as a render of what it found
EMBED_INLINE void cli_driver(const CatalogJobsCtx *args)
{
    const char *root = args->root;
    Catalog *catalog = args->catalog;
    char source[PATH_MAX_LEN];
    char file[PATH_MAX_LEN];
    char tracker[PATH_MAX_LEN];
    char base[PATH_MAX_LEN];
    char cfg[PATH_MAX_LEN];
    EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = root,
               .name = "examples/cell_tracking/src/track_driver/track_driver.cu", .path_out = source);
    char *const text = EMBED_CALL(cli_catalog_path_out_internal.script_alloc, CliCatalogPathOutCtx, .path = source);
    if (text == EMBED_NULL)
    {
        return;
    }
    (void)EMBED_CALL(cli_catalog_names_internal.names_capacity, CliCatalogNamesCtx, .names = &args->jobs->parts,
                     .max = EMBED_CALL(cli_catalog_capacity_internal.driver_parts, CliCatalogCapacityCtx,
                                       .source = text, .parts = EMBED_NULL, .capacity = 0u));
    const unsigned int parts =
        (args->jobs->parts.name != EMBED_NULL)
            ? EMBED_CALL(cli_catalog_capacity_internal.driver_parts, CliCatalogCapacityCtx, .source = text,
                         .parts = args->jobs->parts.name, .capacity = args->jobs->parts.capacity)
            : 0u;
    g_platform_guard->buf_release(text, g_catalog_owner);
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = root, .path = source, .relative_out = file);
    char *const reserved = EMBED_CALL(cli_catalog_path_internal.about_alloc, CliCatalogPathCtx, .path = source);
    const char *const about = (reserved != EMBED_NULL) ? reserved : "";
    EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = root,
               .name = "examples/cell_tracking", .path_out = tracker);
    EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = tracker, .name = "base.cfg",
               .path_out = base);
    EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = tracker, .name = "cfg",
               .path_out = cfg);
    unsigned int runs = 0u;
    if (EMBED_CALL(cli_catalog_max_internal.paths_capacity, CliCatalogMaxCtx, .paths = &args->jobs->runs, .max = 1u))
    {
        EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = root, .path = base,
                   .relative_out = args->jobs->runs.path[0]);
        runs = EMBED_CALL(cli_catalog_filter_internal.paths, CliCatalogFilterCtx, .root = root, .dir = cfg,
                          .filter = cli_catalog_is_cfg, .list = &args->jobs->runs, .at = 1u);
    }

    EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = catalog, .id = "ingest/track_driver",
               .group = "ingest", .title = "track_driver --ingest", .file = file, .about = about, .opens = "");
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "source", .type = "dir",
               .required = 1);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "axes", .type = "word",
               .required = 0);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "channel", .type = "word",
               .required = 0);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "set", .type = "save-dir",
               .required = 1);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "samples", .type = "words",
               .required = 0);
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = catalog, .program = PROGRAM_BUILT,
               .text = "track_driver", .tool_program = EMBED_NULL, .system = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_LIT, .a = "--ingest",
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_FLAG, .a = "--source",
               .b = "source", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_FLAG, .a = "--axes",
               .b = "axes", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_FLAG,
               .a = "--channel", .b = "channel", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(toolchains_set, CatalogJobsCtx, .jobs = args->jobs, .catalog = catalog);

    EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = catalog, .id = "run/track_driver", .group = "run",
               .title = "track_driver --run", .file = file, .about = about, .opens = "");
    EMBED_CALL(executables_choice, CatalogJobsCtx, .jobs = args->jobs, .catalog = catalog, .key = "cfg",
               .list = args->jobs->runs.path, .count = runs, .required = 0);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "cfg-out", .type = "save",
               .required = 0);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "run", .type = "many",
               .required = 0);
    for (unsigned int at = 0u; at < parts; at += 1u)
    {
        EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = catalog,
                   .choice = args->jobs->parts.name[at]);
    }
    EMBED_CALL(catalog_choice_table.words, CatalogChoiceCfg, .catalog = catalog);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "set", .type = "dir",
               .required = 0);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "samples", .type = "words",
               .required = 0);
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = catalog, .program = PROGRAM_BUILT,
               .text = "track_driver", .tool_program = EMBED_NULL, .system = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_FLAG, .a = "--cfg",
               .b = "cfg", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_FLAG,
               .a = "--cfg-out", .b = "cfg-out", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_EACH, .a = "--run",
               .b = "run", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_WORDS,
               .a = "arguments", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(toolchains_set, CatalogJobsCtx, .jobs = args->jobs, .catalog = catalog);

    EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = catalog, .id = "render/track_driver",
               .group = "render", .title = "track_driver --vis", .file = file, .about = about, .opens = "");
    EMBED_CALL(executables_choice, CatalogJobsCtx, .jobs = args->jobs, .catalog = catalog, .key = "cfg",
               .list = args->jobs->runs.path, .count = runs, .required = 0);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "vis", .type = "save",
               .required = 0);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "export", .type = "save",
               .required = 0);
    EMBED_CALL(catalog_choice_table.words, CatalogChoiceCfg, .catalog = catalog);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "set", .type = "dir",
               .required = 0);
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "samples", .type = "words",
               .required = 0);
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = catalog, .program = PROGRAM_BUILT,
               .text = "track_driver", .tool_program = EMBED_NULL, .system = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_FLAG, .a = "--cfg",
               .b = "cfg", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_FLAG, .a = "--vis",
               .b = "vis", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_FLAG, .a = "--export",
               .b = "export", .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_WORDS,
               .a = "arguments", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(toolchains_set, CatalogJobsCtx, .jobs = args->jobs, .catalog = catalog);
    g_platform_guard->buf_release(reserved, g_catalog_owner);
}

// The other runners: the Navier-Stokes programs on their cfgs and the qasm circuits
EMBED_INLINE void cli_runners(const CatalogJobsCtx *args)
{
    const char *root = args->root;
    Catalog *catalog = args->catalog;
    char navier[PATH_MAX_LEN];
    char script[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = root,
               .name = "examples/navier_stokes/run.sh", .path_out = navier);
    char *const text = EMBED_CALL(cli_catalog_path_out_internal.script_alloc, CliCatalogPathOutCtx, .path = navier);
    if (text != EMBED_NULL)
    {
        (void)EMBED_CALL(cli_catalog_names_internal.names_capacity, CliCatalogNamesCtx, .names = &args->jobs->parts,
                         .max = EMBED_CALL(cli_catalog_text_variable_internal.case_names, CliCatalogTextVariableCtx,
                                           .text_read = text, .variable = "PROGRAM", .names_callback = EMBED_NULL,
                                           .capacity = 0u));
        const unsigned int programs =
            (args->jobs->parts.name != EMBED_NULL)
                ? EMBED_CALL(cli_catalog_text_variable_internal.case_names, CliCatalogTextVariableCtx,
                             .text_read = text, .variable = "PROGRAM", .names_callback = args->jobs->parts.name,
                             .capacity = args->jobs->parts.capacity)
                : 0u;
        g_platform_guard->buf_release(text, g_catalog_owner);
        EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = root,
                   .name = "examples/navier_stokes/cfg", .path_out = folder);
        const unsigned int configs =
            EMBED_CALL(cli_catalog_filter_internal.paths, CliCatalogFilterCtx, .root = root, .dir = folder,
                       .filter = cli_catalog_is_cfg, .list = &args->jobs->runs, .at = 0u);
        EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = root, .path = navier, .relative_out = script);
        EMBED_CALL(cli_catalog_path_internal.script_job, CliCatalogPathCtx, .catalog = catalog, .root = root,
                   .group = "run", .path = navier, .title = EMBED_NULL, .opens = "");
        EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "program", .type = "choice",
                   .required = 1);
        for (unsigned int at = 0u; at < programs; at += 1u)
        {
            EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = catalog,
                       .choice = args->jobs->parts.name[at]);
        }
        EMBED_CALL(executables_choice, CatalogJobsCtx, .jobs = args->jobs, .catalog = catalog, .key = "cfg",
                   .list = args->jobs->runs.path, .count = configs, .required = 1);
        EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = catalog, .program = PROGRAM_BASH,
                   .text = script, .tool_program = EMBED_NULL, .system = 0);
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_VALUE,
                   .a = "program", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_VALUE, .a = "cfg",
                   .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    }
    char qasm[PATH_MAX_LEN];
    EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = root,
               .name = "examples/qasm/run.sh", .path_out = qasm);
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = qasm))
    {
        EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = root,
                   .name = "examples/qasm/test", .path_out = folder);
        const unsigned int circuits =
            EMBED_CALL(cli_catalog_filter_internal.paths, CliCatalogFilterCtx, .root = root, .dir = folder,
                       .filter = cli_catalog_is_qasm, .list = &args->jobs->runs, .at = 0u);
        EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = root, .path = qasm, .relative_out = script);
        EMBED_CALL(cli_catalog_path_internal.script_job, CliCatalogPathCtx, .catalog = catalog, .root = root,
                   .group = "run", .path = qasm, .title = EMBED_NULL, .opens = "");
        EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "circuit",
                   .type = "choice-or-file", .required = 1);
        for (unsigned int at = 0u; at < circuits; at += 1u)
        {
            EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = catalog,
                       .choice = args->jobs->runs.path[at]);
        }
        EMBED_CALL(catalog_choice_table.words, CatalogChoiceCfg, .catalog = catalog);
        EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = catalog, .program = PROGRAM_BASH,
                   .text = script, .tool_program = EMBED_NULL, .system = 0);
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_WORDS,
                   .a = "arguments", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
        EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_VALUE,
                   .a = "circuit", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    }
}

// one page builder's job, where its path is not one seen before
EMBED_INLINE void cli_view(const CatalogJobsCtx *args)
{
    const char *root = args->root;
    Catalog *catalog = args->catalog;
    const char *path = args->path;
    unsigned int *seen = args->seen;
    for (unsigned int at = 0u; at < *seen; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->jobs->paths.path[at], .other = path, .cap = POOL_BYTES}))
        {
            return;
        }
    }
    if (*seen < args->jobs->paths.capacity)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->jobs->paths.path[*seen],
                                .src = path,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u});
        *seen += 1u;
    }
    char file[PATH_MAX_LEN];
    char stem[NAME_MAX_LEN];
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = root, .path = path, .relative_out = file);
    EMBED_CALL(cli_catalog_path_out_internal.stem, CliCatalogPathOutCtx, .path = path, .out = stem);
    const char *title = stem;
    while (cellul.starts(&(CatenaFinitaCfg){.src = title, .other = "build_", .cap = POOL_BYTES}))
    {
        title += 6;
    }
    EMBED_CALL(cli_catalog_path_internal.script_job, CliCatalogPathCtx, .catalog = catalog, .root = root,
               .group = "view", .path = path, .title = title, .opens = "views");
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = catalog, .key = "input", .type = "file",
               .required = 0);
    EMBED_CALL(catalog_choice_table.words, CatalogChoiceCfg, .catalog = catalog);
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = catalog, .program = PROGRAM_PYTHON,
               .text = file, .tool_program = EMBED_NULL, .system = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_VALUE, .a = "input",
               .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_WORDS,
               .a = "arguments", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
}

// Every page builder: the viewers, and the builders beside the examples that write a page. A builder that takes a file
// as its first word gets one, and every one takes free words after it
EMBED_INLINE void cli_views(const CatalogJobsCtx *args)
{
    char examples[PATH_MAX_LEN];
    unsigned int positions = 0u;
    unsigned int seen = 0u;
    EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = args->root, .name = "examples",
               .path_out = examples);
    EMBED_CALL(cli_catalog_folder_internal.entries, CliCatalogFolderCtx, .folder = examples, .folders = 1,
               .filter = EMBED_NULL, .entries = &args->jobs->subjects);
    (void)EMBED_CALL(cli_catalog_max_internal.paths_capacity, CliCatalogMaxCtx, .paths = &args->jobs->runs,
                     .max = 1u + (2u * args->jobs->subjects.count));
    if (args->jobs->runs.capacity != 0u)
    {
        EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = args->root,
                   .name = "examples/00_blob_viz_tools", .path_out = args->jobs->runs.path[positions]);
        positions += 1u;
    }
    for (unsigned int at = 0u; (at < args->jobs->subjects.count) && ((positions + 2u) <= args->jobs->runs.capacity);
         at += 1u)
    {
        char subject[PATH_MAX_LEN];
        EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = examples,
                   .name = args->jobs->subjects.name[at], .path_out = subject);
        EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = subject, .name = "maint",
                   .path_out = args->jobs->runs.path[positions]);
        memor.cpy(&(MemoriaCfg){.dst = args->jobs->runs.path[positions + 1u],
                                .src = subject,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = subject, .cap = POOL_BYTES}) + 1u});
        positions += 2u;
    }
    for (unsigned int at = 0u; at < positions; at += 1u)
    {
        char path[PATH_MAX_LEN];
        EMBED_CALL(cli_catalog_folder_internal.entries, CliCatalogFolderCtx, .folder = args->jobs->runs.path[at],
                   .folders = 0, .filter = cli_catalog_is_builder, .entries = &args->jobs->files);
        (void)EMBED_CALL(cli_catalog_max_internal.paths_capacity, CliCatalogMaxCtx, .paths = &args->jobs->paths,
                         .max = seen + args->jobs->files.count);
        for (unsigned int each = 0u; each < args->jobs->files.count; each += 1u)
        {
            EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx,
                       .folder = args->jobs->runs.path[at], .name = args->jobs->files.name[each], .path_out = path);
            EMBED_CALL(cli_view, CatalogJobsCtx, .jobs = args->jobs, .root = args->root, .catalog = args->catalog,
                       .path = path, .seen = &seen);
        }
        EMBED_CALL(cli_catalog_folder_internal.entries, CliCatalogFolderCtx, .folder = args->jobs->runs.path[at],
                   .folders = 0, .filter = cli_catalog_is_figure, .entries = &args->jobs->files);
        (void)EMBED_CALL(cli_catalog_max_internal.paths_capacity, CliCatalogMaxCtx, .paths = &args->jobs->paths,
                         .max = seen + args->jobs->files.count);
        for (unsigned int each = 0u; each < args->jobs->files.count; each += 1u)
        {
            EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx,
                       .folder = args->jobs->runs.path[at], .name = args->jobs->files.name[each], .path_out = path);
            EMBED_CALL(cli_view, CatalogJobsCtx, .jobs = args->jobs, .root = args->root, .catalog = args->catalog,
                       .path = path, .seen = &seen);
        }
    }
}

// whether a folder is a stage's: its name two or more characters, a digit and then `_`
EMBED_INLINE int cli_is_stage(const CatalogJobsCtx *args)
{
    return (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) > 2u) && (args->name[0] >= '0') &&
           (args->name[0] <= '9') && (args->name[1] == '_');
}

// the job of the stage script `name` in the stage folder `path` of the subject folder `under`, its path listed after
// the `seen` listed before it
EMBED_INLINE void cli_stage_script(const CatalogJobsCtx *args)
{
    const char *root = args->root;
    Catalog *catalog = args->catalog;
    unsigned int *seen = args->seen;
    char script[PATH_MAX_LEN];
    char file[PATH_MAX_LEN];
    char title[PATH_MAX_LEN];
    EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = args->path, .name = args->name,
               .path_out = script);
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = root, .path = script, .relative_out = file);
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = args->under, .path = script, .relative_out = title);
    if (*seen < args->jobs->paths.capacity)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->jobs->paths.path[*seen],
                                .src = file,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = file, .cap = POOL_BYTES}) + 1u});
        *seen += 1u;
    }
    EMBED_CALL(cli_catalog_path_internal.script_job, CliCatalogPathCtx, .catalog = catalog, .root = root,
               .group = "stage", .path = script, .title = title, .opens = "");
    EMBED_CALL(catalog_choice_table.words, CatalogChoiceCfg, .catalog = catalog);
    EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = catalog, .program = PROGRAM_PYTHON,
               .text = file, .tool_program = EMBED_NULL, .system = 0);
    EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_WORDS,
               .a = "arguments", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
}

// Each subject's stage scripts, one job a script. Also one pipeline a subject, which runs its stages in order and stops
// at the first that fails
EMBED_INLINE void cli_stages(const CatalogJobsCtx *args)
{
    const char *root = args->root;
    Catalog *catalog = args->catalog;
    char examples[PATH_MAX_LEN];
    EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = root, .name = "examples",
               .path_out = examples);
    EMBED_CALL(cli_catalog_folder_internal.entries, CliCatalogFolderCtx, .folder = examples, .folders = 1,
               .filter = EMBED_NULL, .entries = &args->jobs->subjects);
    for (unsigned int at = 0u; at < args->jobs->subjects.count; at += 1u)
    {
        char subject[PATH_MAX_LEN];
        EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = examples,
                   .name = args->jobs->subjects.name[at], .path_out = subject);
        EMBED_CALL(cli_catalog_folder_internal.entries, CliCatalogFolderCtx, .folder = subject, .folders = 1,
                   .filter = EMBED_NULL, .entries = &args->jobs->inner);
        unsigned int every = 0u;
        for (unsigned int stage = 0u; stage < args->jobs->inner.count; stage += 1u)
        {
            if (!EMBED_CALL(cli_is_stage, CatalogJobsCtx, .jobs = args->jobs, .name = args->jobs->inner.name[stage]))
            {
                continue;
            }
            char folder[PATH_MAX_LEN];
            EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = subject,
                       .name = args->jobs->inner.name[stage], .path_out = folder);
            EMBED_CALL(cli_catalog_folder_internal.entries, CliCatalogFolderCtx, .folder = folder, .folders = 0,
                       .filter = cli_catalog_is_py, .entries = &args->jobs->files);
            (void)EMBED_CALL(cli_catalog_max_internal.paths_capacity, CliCatalogMaxCtx, .paths = &args->jobs->paths,
                             .max = every + args->jobs->files.count);
            for (unsigned int each = 0u; each < args->jobs->files.count; each += 1u)
            {
                EMBED_CALL(cli_stage_script, CatalogJobsCtx, .jobs = args->jobs, .root = root, .catalog = catalog,
                           .path = folder, .under = subject, .name = args->jobs->files.name[each], .seen = &every);
            }
        }
        if (every == 0u)
        {
            continue;
        }
        char name[NAME_MAX_LEN];
        char id[PATH_MAX_LEN];
        char file[PATH_MAX_LEN];
        char readme[PATH_MAX_LEN];
        EMBED_CALL(cli_catalog_path_out_internal.stem, CliCatalogPathOutCtx, .path = subject, .out = name);
        VerbaLinea line = {id, EMBED_SIZEOF(id), 0ULL};
        mmgr_line_put(&line, "pipeline/");
        mmgr_line_put(&line, name);
        mmgr_line_finish(&line);
        EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = root, .path = subject, .relative_out = file);
        EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = subject,
                   .name = "README.md", .path_out = readme);
        char *const about =
            EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = readme)
                ? EMBED_CALL(cli_catalog_path_out_internal.markdown_alloc, CliCatalogPathOutCtx, .path = readme)
                : EMBED_NULL;
        EMBED_CALL(catalog_id_group.job, CatalogIdGroupCfg, .catalog = catalog, .id = id, .group = "pipeline",
                   .title = name, .file = file, .about = (about != EMBED_NULL) ? about : "", .opens = "");
        g_platform_guard->buf_release(about, g_catalog_owner);
        for (unsigned int each = 0u; each < every; each += 1u)
        {
            EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = catalog, .program = PROGRAM_PYTHON,
                       .text = args->jobs->paths.path[each], .tool_program = EMBED_NULL, .system = 0);
            EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = catalog, .type_u32 = ARG_WORDS,
                       .a = "arguments", .b = EMBED_NULL, .c = EMBED_NULL, .d = EMBED_NULL, .separated = 0);
        }
    }
}

// every file named `name` under `under`, here and in its folders depth first, put into the list from `count`: the
// count after
static unsigned int cli_collect(const CatalogJobsCtx *args)
{
    const char *name = args->name;
    unsigned int count = args->count;
    char here[PATH_MAX_LEN];
    EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = args->under, .name = name,
               .path_out = here);
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = here) &&
        EMBED_CALL(cli_catalog_max_internal.paths_capacity, CliCatalogMaxCtx, .paths = &args->jobs->paths,
                   .max = count + 1u))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->jobs->paths.path[count],
                                .src = here,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = here, .cap = POOL_BYTES}) + 1u});
        count += 1u;
    }
    if (args->depth >= 16u)
    {
        return count;
    }
    // the folders read before the walk goes down. Thus a deeper read takes another work state
    EMBED_CALL(cli_catalog_folder_internal.entries, CliCatalogFolderCtx, .folder = args->under, .folders = 1,
               .filter = EMBED_NULL, .entries = &args->jobs->dirs[args->depth]);
    for (unsigned int at = 0u; at < args->jobs->dirs[args->depth].count; at += 1u)
    {
        char dir[PATH_MAX_LEN];
        EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = args->under,
                   .name = args->jobs->dirs[args->depth].name[at], .path_out = dir);
        count = EMBED_CALL(cli_collect, CatalogJobsCtx, .jobs = args->jobs, .under = dir, .name = name, .count = count,
                           .depth = args->depth + 1u);
    }
    g_platform_guard->buf_release((&args->jobs->dirs[args->depth])->name, g_catalog_owner);
    (&args->jobs->dirs[args->depth])->name = EMBED_NULL;
    (&args->jobs->dirs[args->depth])->count = 0u;
    (&args->jobs->dirs[args->depth])->capacity = 0u;
    return count;
}

// The test suites: every run.sh under utils/test and under an example's test folder
EMBED_INLINE void cli_tests(const CatalogJobsCtx *args)
{
    const char *root = args->root;
    Catalog *catalog = args->catalog;
    char under[PATH_MAX_LEN];
    char examples[PATH_MAX_LEN];
    EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = root, .name = "utils/test",
               .path_out = under);
    unsigned int count = EMBED_CALL(cli_collect, CatalogJobsCtx, .jobs = args->jobs, .under = under, .name = "run.sh",
                                    .count = 0u, .depth = 0u);
    EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = root, .name = "examples",
               .path_out = examples);
    EMBED_CALL(cli_catalog_folder_internal.entries, CliCatalogFolderCtx, .folder = examples, .folders = 1,
               .filter = EMBED_NULL, .entries = &args->jobs->subjects);
    for (unsigned int at = 0u; at < args->jobs->subjects.count; at += 1u)
    {
        char subject[PATH_MAX_LEN];
        EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = examples,
                   .name = args->jobs->subjects.name[at], .path_out = subject);
        EMBED_CALL(cli_catalog_folder_name_internal.join, CliCatalogFolderNameCtx, .folder = subject, .name = "test",
                   .path_out = under);
        count = EMBED_CALL(cli_collect, CatalogJobsCtx, .jobs = args->jobs, .under = under, .name = "run.sh",
                           .count = count, .depth = 0u);
    }
    EMBED_CALL(text_paths.paths_sort, TextPathsCfg, .paths = args->jobs->paths.path, .count = count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(cli_catalog_path_internal.bash_alone, CliCatalogPathCtx, .catalog = catalog, .root = root,
                   .group = "test", .path = args->jobs->paths.path[at]);
    }
}

void command_line_catalog_read(const CatalogRootCfg *args)
{
    CliCatalogJobsWorkState *const jobs = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*jobs), g_catalog_owner);
    if (jobs == EMBED_NULL)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = jobs, .val = 0, .bytes = EMBED_SIZEOF(*jobs)});
    EMBED_CALL(cli_catalog_path_internal.builds, CliCatalogPathCtx, .root = args->root, .catalog = args->catalog);
    catalog_root.executables_jobs(args);
    catalog_root.deploy_jobs(args);
    catalog_root.query_jobs(args);
    EMBED_CALL(cli_driver, CatalogJobsCtx, .jobs = jobs, .root = args->root, .catalog = args->catalog);
    EMBED_CALL(cli_runners, CatalogJobsCtx, .jobs = jobs, .root = args->root, .catalog = args->catalog);
    EMBED_CALL(cli_catalog_path_internal.sims, CliCatalogPathCtx, .root = args->root, .catalog = args->catalog);
    EMBED_CALL(cli_views, CatalogJobsCtx, .jobs = jobs, .root = args->root, .catalog = args->catalog);
    EMBED_CALL(cli_stages, CatalogJobsCtx, .jobs = jobs, .root = args->root, .catalog = args->catalog);
    EMBED_CALL(cli_tests, CatalogJobsCtx, .jobs = jobs, .root = args->root, .catalog = args->catalog);
    g_platform_guard->buf_release(jobs->runs.path, g_catalog_owner);
    jobs->runs.path = EMBED_NULL;
    jobs->runs.capacity = 0u;
    g_platform_guard->buf_release(jobs->parts.name, g_catalog_owner);
    jobs->parts.name = EMBED_NULL;
    jobs->parts.count = 0u;
    jobs->parts.capacity = 0u;
    g_platform_guard->buf_release(jobs->paths.path, g_catalog_owner);
    jobs->paths.path = EMBED_NULL;
    jobs->paths.capacity = 0u;
    g_platform_guard->buf_release(jobs->subjects.name, g_catalog_owner);
    jobs->subjects.name = EMBED_NULL;
    jobs->subjects.count = 0u;
    jobs->subjects.capacity = 0u;
    g_platform_guard->buf_release(jobs->inner.name, g_catalog_owner);
    jobs->inner.name = EMBED_NULL;
    jobs->inner.count = 0u;
    jobs->inner.capacity = 0u;
    g_platform_guard->buf_release(jobs->files.name, g_catalog_owner);
    jobs->files.name = EMBED_NULL;
    jobs->files.count = 0u;
    jobs->files.capacity = 0u;
    for (unsigned int depth = 0u; depth < 17u; depth += 1u)
    {
        g_platform_guard->buf_release((&jobs->dirs[depth])->name, g_catalog_owner);
        (&jobs->dirs[depth])->name = EMBED_NULL;
        (&jobs->dirs[depth])->count = 0u;
        (&jobs->dirs[depth])->capacity = 0u;
    }
    g_platform_guard->buf_release(jobs, g_catalog_owner);
}
