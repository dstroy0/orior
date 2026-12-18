// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// builds.c: a build file's type by its name. Also its check, its completion, the names that SCons gives it, and the
// line that updates every snapshot dependency of its build. Each goes to the reader of its type. One check runs at a
// time, with its findings in their own capacity
#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "gradle_internal.h"
#include "maven_internal.h"
#include "scons_internal.h"
#include "version_catalog_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

unsigned int cli_build_type_get(const CliBuildsPathCfg *args)
{
    const char *name = args->path;
    const unsigned long long name_end =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->path + name_end) : name;
    char lower[CLI_NAME_MAX_LEN];
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES});
    if (length >= sizeof(lower))
    {
        return 0u;
    }
    for (embed_word at = 0u; at <= length; at += 1u)
    {
        // Explicit cast reads the byte as its code point
        lower[at] = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)name[at]});
    }
    if (EMBED_CALL(cli_text_size_suffix.ends, CliTextSizeSuffixCfg, .text = lower, .size = length,
                   .suffix = ".gradle") ||
        EMBED_CALL(cli_text_size_suffix.ends, CliTextSizeSuffixCfg, .text = lower, .size = length,
                   .suffix = ".gradle.kts"))
    {
        return CLI_BUILD_GRADLE;
    }
    if (EMBED_CALL(cli_text_size_suffix.ends, CliTextSizeSuffixCfg, .text = lower, .size = length,
                   .suffix = ".versions.toml"))
    {
        return CLI_BUILD_CATALOG;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = lower, .other = "pom.xml", .cap = CLI_POOL_BYTES}))
    {
        return CLI_BUILD_MAVEN;
    }
    if ((cellul.eq(&(CatenaFinitaCfg){.src = lower, .other = "sconstruct", .cap = CLI_POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = lower, .other = "sconscript", .cap = CLI_POOL_BYTES})))
    {
        return CLI_BUILD_SCONS;
    }
    return 0u;
}

// What one call of cli_build_check works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliBuildFindings found;
} CliBuildCheckCell;

// cli_build_check, working in `cell`
static void cli_build_check_with(const CliBuildsPathCfg *args, CliBuildCheckCell *cell)
{
    EMBED_CALL(cli_builds_lines.build_findings_begin, CliBuildsLinesCfg, .found = &cell->found);
    CliBuildLines lines;
    unsigned int *const starts = EMBED_CALL(cli_builds_text_size.build_lines_alloc, CliBuildsTextSizeCfg,
                                            .text = args->text, .size = args->size, .lines_out = &lines);
    const unsigned int type = cli_builds_path.build_type_get(args);
    switch (type)
    {
    case CLI_BUILD_GRADLE: {
        EMBED_CALL(cli_gradle_text_size_internal.check, CliGradleTextSizeCtx, .root = args->root, .path = args->path,
                   .text = args->text, .size = args->size, .lines = &lines, .found = &cell->found);
        break;
    }
    case CLI_BUILD_CATALOG: {
        EMBED_CALL(cli_version_catalog_text_internal.versions_check, CliVersionCatalogTextCtx, .root = args->root,
                   .path = args->path, .text = args->text, .size = args->size, .lines = &lines, .found = &cell->found);
        break;
    }
    case CLI_BUILD_MAVEN: {
        EMBED_CALL(cli_maven_text_internal.check, CliMavenTextCtx, .root = args->root, .path = args->path,
                   .text = args->text, .size = args->size, .lines = &lines, .found = &cell->found);
        break;
    }
    case CLI_BUILD_SCONS: {
        EMBED_CALL(cli_scons_text_internal.check, CliSconsTextCtx, .root = args->root, .path = args->path,
                   .text = args->text, .size = args->size, .lines = &lines, .found = &cell->found);
        break;
    }
    default: {
        break;
    }
    }
    EMBED_CALL(cli_builds_table.build_findings_write, CliBuildsCfg, .found_read = &cell->found, .out = args->out);
    g_platform_guard->buf_release(cell->found.finding, g_cli_build_owner);
    cell->found = (CliBuildFindings){NULL, 0u, 0u, NULL, 0u, 0u, NULL, 0u, 0u, 0};
    g_platform_guard->buf_release(starts, g_cli_build_owner);
}

void cli_build_check(const CliBuildsPathCfg *args)
{
    CliBuildCheckCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_build_owner);
    if (cell == NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    cli_build_check_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_build_owner);
}

void cli_build_complete(const CliBuildsPathCfg *args)
{
    const unsigned long long at = cli_builds_path.build_byte_at(args);
    const unsigned int type = cli_builds_path.build_type_get(args);
    switch (type)
    {
    case CLI_BUILD_GRADLE: {
        EMBED_CALL(cli_gradle_text_internal.complete, CliGradleTextCtx, .root = args->root, .path = args->path,
                   .text = args->text, .size = args->size, .at = at, .items = args->items);
        break;
    }
    case CLI_BUILD_CATALOG: {
        EMBED_CALL(cli_version_catalog_text_size_at_internal.versions_complete, CliVersionCatalogTextSizeAtCtx,
                   .text = args->text, .size = args->size, .at_u64 = at, .items = args->items);
        break;
    }
    case CLI_BUILD_MAVEN: {
        EMBED_CALL(cli_maven_text_size_internal.complete, CliMavenTextSizeCtx, .path = args->path, .text = args->text,
                   .size = args->size, .at_u64 = at, .items = args->items);
        break;
    }
    case CLI_BUILD_SCONS: {
        EMBED_CALL(cli_scons_text_size_internal.complete, CliSconsTextSizeCtx, .text = args->text, .size = args->size,
                   .at = at, .items = args->items);
        break;
    }
    default: {
        break;
    }
    }
    EMBED_CALL(cli_edits_items.completions_unique, CliEditsItemsCfg, .items = args->items);
}

void cli_build_input_names(const CliBuildsPathTextCfg *args)
{
    const char *path = args->path;
    if (EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = path) == CLI_BUILD_SCONS)
    {
        EMBED_CALL(cli_scons_text_size_context_internal.free, CliSconsTextSizeContextCtx, .text = args->text,
                   .size = args->size, .each_callback = args->each, .context = args->context);
    }
}

typedef struct
{
    const char *from;
    char *out;
} BuildsCtx;
// `from` copied into `out`, sized for CLI_PATH_MAX_LEN
EMBED_INLINE void builds_copy(const BuildsCtx *args)
{
    VerbaLinea line = {args->out, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->from);
    (void)mmgr_line_finish(&line);
}

// The program in `out` made the whole path of its file, for a start that runs it with no shell. A wrapper that a shell
// finds from the folder `from` as `./name` or `../name` takes the first ending of the system that names a file, as
// `mvnw.cmd` on Windows. Any other program is the first file of its name along PATH, and stays as it is where PATH
// holds none
EMBED_INLINE void builds_wrapper_whole(const BuildsCtx *args)
{
    if (args->out[0] != '.')
    {
        char found[CLI_PATH_MAX_LEN];
        const char *const names[1] = {args->out};
        if (EMBED_CALL(cli_toolchains_names.on_path, CliToolchainsNamesCfg, .names = names, .count = 1u,
                       .program = found))
        {
            EMBED_CALL(builds_copy, BuildsCtx, .from = found, .out = args->out);
        }
        return;
    }
    char joined[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->from, .relative = args->out, .joined = joined);
    for (unsigned int at = 0u; at < g_cli_system_facts.program_end_count; at += 1u)
    {
        char named[CLI_PATH_MAX_LEN];
        VerbaLinea line = {named, sizeof(named), 0ULL};
        mmgr_line_put(&line, joined);
        mmgr_line_put(&line, g_cli_system_facts.program_ends[at]);
        if ((mmgr_line_finish(&line) != 0ULL) &&
            EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = named))
        {
            EMBED_CALL(builds_copy, BuildsCtx, .from = named, .out = args->out);
            return;
        }
    }
}

int cli_build_snapshots_words(const CliBuildsPathRootCfg *args)
{
    static const char *const s_adjacent[3] = {"pom.xml", "build.gradle", "build.gradle.kts"};
    static const char *const s_top[5] = {"pom.xml", "build.gradle", "build.gradle.kts", "settings.gradle",
                                         "settings.gradle.kts"};
    char positions[9][CLI_PATH_MAX_LEN];
    unsigned int count = 0u;
    if (args->path != NULL)
    {
        EMBED_CALL(builds_copy, BuildsCtx, .from = args->path, .out = positions[count]);
        count += 1u;
        char above[CLI_PATH_MAX_LEN];
        for (unsigned int at = 0u;
             EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = args->path, .out = above) &&
             (at < 3u);
             at += 1u)
        {
            EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = above, .relative = s_adjacent[at],
                       .joined = positions[count]);
            count += 1u;
        }
    }
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = s_top[at],
                   .joined = positions[count]);
        count += 1u;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int type = EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = positions[at]);
        if (!EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = positions[at]))
        {
            continue;
        }
        if (type == CLI_BUILD_MAVEN)
        {
            if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = positions[at],
                            .out = args->folder_out))
            {
                EMBED_CALL(builds_copy, BuildsCtx, .from = args->root, .out = args->folder_out);
            }
            EMBED_CALL(cli_maven_out_internal.program, CliMavenOutCtx, .root = args->root, .folder = args->folder_out,
                       .out_capacity = args->program_out);
            args->flags_out[0] = "-U";
            args->flags_out[1] = "dependency:resolve";
        }
        else if ((type == CLI_BUILD_GRADLE) || (type == CLI_BUILD_CATALOG))
        {
            EMBED_CALL(cli_gradle_root_internal.build_root, CliGradleRootCtx, .root = args->root, .path = positions[at],
                       .out = args->folder_out);
            EMBED_CALL(cli_builds_internal.gradle_program, CliBuildsCtx, .folder = args->folder_out,
                       .out = args->program_out);
            args->flags_out[0] = "--refresh-dependencies";
            args->flags_out[1] = "dependencies";
        }
        else
        {
            continue;
        }
        EMBED_CALL(builds_wrapper_whole, BuildsCtx, .from = args->folder_out, .out = args->program_out);
        return 1;
    }
    mmgr_line_put(args->err_msg, cli_message("builds.no-maven-gradle-build"));
    return 0;
}

// The update of the snapshots on its job: its job, the tree's top that it reads, and 1 while it runs. The job alone
// writes `running` back to 0, as its last act on the record. `started` is 1 where a job started that no wait met yet,
// and the window's thread alone reads and writes it
static struct
{
    CliThread thread;
    char root[CLI_PATH_MAX_LEN];
    embed_atomic_u32 running;
    int started;
} s_snapshots;

// The update of the tree's snapshots run to its end in the build's folder, with no shell and no process after it. A
// notice then tells how it ended
static void builds_snapshots_job(void *context)
{
    (void)context;
    char folder[CLI_PATH_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    const char *flags[2] = {NULL, NULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int good = 0;
    if (cli_build_snapshots_words(&(CliBuildsPathRootCfg){.path = NULL,
                                                          .root = s_snapshots.root,
                                                          .folder_out = folder,
                                                          .program_out = program,
                                                          .flags_out = flags,
                                                          .err_msg = &err_msg}))
    {
        const char *const words[4] = {program, flags[0], flags[1], NULL};
        CliRunResult *const run_result = cli_run_result_alloc();
        const int ran =
            (run_result != NULL) && EMBED_CALL(cli_words_internal.run_result_feed, CliWordsCtx, .words = words,
                                               .folder = folder, .settings = NULL, .count = 0u, .input = "",
                                               .length = 0ULL, .run_result = run_result, .err_msg = &err_msg);
        good = ran && (run_result->code == 0LL);
        if (run_result == NULL)
        {
            mmgr_line_put(&err_msg, cli_message("builds.pool-no-room-output"));
        }
        else if (ran && !good)
        {
            char code[24];
            VerbaLinea code_line = {code, sizeof(code), 0ULL};
            mmgr_line_decimal_signed(&code_line, run_result->code);
            (void)mmgr_line_finish(&code_line);
            cli_message_put(&(CliMessageCfg){.id = "builds.snapshots-update-exit-code",
                                             .out = &err_msg,
                                             .names = (const char *const[]){"code"},
                                             .values = (const char *const[]){code},
                                             .count = 1u});
        }
        if (run_result != NULL)
        {
            EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
        }
    }
    (void)mmgr_line_finish(&err_msg);
    cli_notice_post(&(CliNoticesCfg){.text = good ? cli_message("builds.snapshots-up-to-date") : why, .failed = !good});
    EMBED_ATOMIC_STORE(&s_snapshots.running, 0u);
}

int cli_build_snapshots_update(const CliBuildsPathRootCfg *args)
{
    // the snapshots are a tree's, and a window with no tree passes none
    if (args->root == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("root.no-folder-open"));
        return 0;
    }
    if (EMBED_ATOMIC_LOAD(&s_snapshots.running) != 0u)
    {
        mmgr_line_put(args->err_msg, cli_message("builds.update-snapshots-runs-already"));
        return 0;
    }
    cli_build_snapshots_waited();
    EMBED_CALL(builds_copy, BuildsCtx, .from = args->root, .out = s_snapshots.root);
    EMBED_ATOMIC_STORE(&s_snapshots.running, 1u);
    s_snapshots.thread = (CliThread){builds_snapshots_job, NULL, PLATFORM_PRIORITY_WORK, {0}, 0u};
    s_snapshots.started = 1;
    if (!EMBED_CALL(cli_thread_internal.job_start, CliThreadCtx, .thread = &s_snapshots.thread))
    {
        builds_snapshots_job(NULL);
    }
    return 1;
}

void cli_build_snapshots_waited(void)
{
    if (s_snapshots.started)
    {
        EMBED_CALL(cli_thread_internal.job_waited, CliThreadCtx, .thread = &s_snapshots.thread);
        s_snapshots.started = 0;
    }
}
