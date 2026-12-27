// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_programs.c: the command line's words that are programs of their own. The word `write-raised` copies a
// file that impero staged over the file that the reader gave the rights to write. The word `tessera-raised` runs a job
// of tessera's service with the rights that the reader gave (tessera_service.h). The word `deploy` previews, sends or
// rolls back a deployment that the tree names. The word `libraries` reports what a program loads and from where. The
// word `sea` builds a script into Node's single executable
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/compute/tessera_service/tessera_service.h"
#include "../../../../includes/develop/executables/executables.h"
#include "../../../../includes/develop/sea/sea.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_internal.h"
#include "../../../../includes/text/messages/messages.h"
#include "../deploy/deploy.h"
#include "../machine/raised.h"
#include "../programs/binary.h"

// What the call reads a program's libraries with, a cell taken as it reads them. That is the report of what it loads,
// and the PATH of orior's jobs, whose folders the call looks in
typedef struct
{
    CliBinaryReport report;
    char path[PATH_TEXT];
} CliProgramsReadState;

// What one call works in: its scratch texts, a cell of the temporary tier that each entry takes and gives back
typedef struct
{
    char err_buf[1u << 14u];
    char line[1u << 16u];
} CliProgramsScratch;

// a line printed written to the output
static void programs_out(const EachLineSizeCfg *args)
{
    unsigned long long size = args->size;
    EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = args->line, .size = size);
}

// a line printed written to the errors
static void programs_err(const EachLineSizeCfg *args)
{
    unsigned long long size = args->size;
    EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = args->line, .size = size);
}

typedef struct
{
    const VerbaLinea *err_msg;
    int code;
    const char *named;
    const char *const *words;
    unsigned int count;
    CliProgramsScratch *scratch;
} CommandLineProgramsCtx;
// why given written to the errors, and `code`
EMBED_INLINE int programs_fail(const CommandLineProgramsCtx *args)
{
    EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = args->err_msg->out,
               .size = mmgr_line_ok(args->err_msg) ? args->err_msg->at : 0ULL);
    return args->code;
}

// `imp deploy <name> <do> <changed> <gone>`, the tree the one --root names or the folder it runs in
EMBED_INLINE int programs_deploy(const CommandLineProgramsCtx *args)
{
    const char *named = args->named;
    const int act =
        (args->count > 2u) ? EMBED_CALL(cli_deploy_table.act_get, CliDeployCfg, .word_text = args->words[2]) : -1;
    if (act < 0)
    {
        EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
                   .text = command_line_message("command-line-programs.deploy-usage"));
        return WRONG;
    }
    char root_text[PATH_MAX_LEN];
    VerbaLinea err_msg = {args->scratch->err_buf, EMBED_SIZEOF(args->scratch->err_buf), 0ULL};
    if ((named != EMBED_NULL) ? !EMBED_CALL(command_line_named.tree, CommandLineNamedCfg, .named = named,
                                            .root = root_text, .err_msg = &err_msg)
                              : !EMBED_CALL(path_capacity_internal.folder_current, PathCapacityCtx,
                                            .path_out = root_text, .capacity_bytes = EMBED_SIZEOF(root_text)))
    {
        if (named == EMBED_NULL)
        {
            mmgr_line_put(&err_msg, command_line_message("command-line-programs.impero-finds-no-folder"));
        }
        return EMBED_CALL(programs_fail, CommandLineProgramsCtx, .err_msg = &err_msg, .code = NO_CODE);
    }
    const int replace =
        (args->count > 3u) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->words[3], .other = "replace them", .cap = POOL_BYTES}));
    const int remove =
        (args->count > 4u) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->words[4], .other = "delete them", .cap = POOL_BYTES}));
    if (!EMBED_CALL(cli_deploy_root.run, CliDeployRootCfg, .root = root_text, .name = args->words[1], .act = act,
                    .replace = replace, .remove = remove, .print = programs_out, .context = EMBED_NULL,
                    .err_msg = &err_msg))
    {
        return EMBED_CALL(programs_fail, CommandLineProgramsCtx, .err_msg = &err_msg, .code = WRONG);
    }
    return 0;
}

// `imp libraries <program>`: each library that the program loads, where the call found it, and the file found. Then
// what the report tells about the program
EMBED_INLINE int programs_libraries(const CommandLineProgramsCtx *args)
{
    static const char *const s_found[] = {"beside",      "system",     "redistributable", "debug_runtime",
                                          "system_path", "orior_path", "build_path",      "missing"};
    if (args->count < 2u)
    {
        EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
                   .text = command_line_message("command-line-programs.libraries-needs-program-read"));
        return WRONG;
    }
    CliProgramsReadState *const read_state =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*read_state), g_command_line_owner);
    if (read_state == EMBED_NULL)
    {
        EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
                   .text = command_line_message("binary-elf.not-enough-memory-read"));
        return WRONG;
    }
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = read_state->path,
               .size = EMBED_SIZEOF(read_state->path));
    // the PATH's folders in the cell the process holds them in
    const ToolchainsFolders folders = toolchains_run_folders();
    VerbaLinea err_msg = {args->scratch->err_buf, EMBED_SIZEOF(args->scratch->err_buf), 0ULL};
    const int read = EMBED_CALL(cli_binary_path_orior_path.read, CliBinaryPathOriorPathCfg, .path = args->words[1],
                                .orior_path = folders.cell, .count = folders.count, .report = &read_state->report,
                                .err_msg = &err_msg);
    if (!read)
    {
        g_platform_guard->buf_release(read_state, g_command_line_owner);
        return EMBED_CALL(programs_fail, CommandLineProgramsCtx, .err_msg = &err_msg, .code = WRONG);
    }
    const CliBinaryReport *const report = &read_state->report;
    for (unsigned int at = 0u; at < report->libraries; at += 1u)
    {
        const CliLibrary *const one = &report->library[at];
        VerbaLinea line = {args->scratch->line, EMBED_SIZEOF(args->scratch->line), 0ULL};
        mmgr_line_put(&line, one->name);
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line,
                      (one->found < (EMBED_SIZEOF(s_found) / EMBED_SIZEOF(s_found[0]))) ? s_found[one->found] : "");
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, one->has_at ? one->at : "");
        EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = args->scratch->line,
                   .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    }
    const QuerySink sink = {programs_err, EMBED_NULL};
    EMBED_CALL(cli_binary_report.report_print, CliBinaryReportCfg, .report_read = report, .sink = sink);
    g_platform_guard->buf_release(read_state, g_command_line_owner);
    return 0;
}

// `imp sea <script> <program> [module]`: the script built into Node's single executable
EMBED_INLINE int programs_sea(const CommandLineProgramsCtx *args)
{
    if (args->count < 3u)
    {
        EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
                   .text = command_line_message("command-line-programs.sea-usage"));
        return WRONG;
    }
    const int module = (args->count > 3u) &&
                       (cellul.eq(&(CatenaFinitaCfg){.src = args->words[3], .other = "module", .cap = POOL_BYTES}));
    char node[PATH_MAX_LEN];
    char made[PATH_MAX_LEN];
    VerbaLinea err_msg = {args->scratch->err_buf, EMBED_SIZEOF(args->scratch->err_buf), 0ULL};
    const QuerySink sink = {programs_out, EMBED_NULL};
    if (!EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = "node", .name = "node", .path = node,
                    .err_msg = &err_msg) ||
        !EMBED_CALL(sea_node.build, SeaNodeCfg, .node = node, .main = args->words[1], .output = args->words[2],
                    .module = module, .sink = sink, .made = made, .err_msg = &err_msg))
    {
        return EMBED_CALL(programs_fail, CommandLineProgramsCtx, .err_msg = &err_msg, .code = WRONG);
    }
    VerbaLinea line = {args->scratch->line, EMBED_SIZEOF(args->scratch->line), 0ULL};
    mmgr_line_put(&line, "made ");
    mmgr_line_put(&line, made);
    EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = args->scratch->line,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    return 0;
}

// command_line_line_program, with its scratch texts in the cell `scratch`
static int cli_line_program_with(const CommandLineWordsCtx *args, CliProgramsScratch *scratch)
{
    int *code = args->code;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->first, .other = "write-raised", .cap = POOL_BYTES}))
    {
        if (args->count < 3u)
        {
            EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
                       .text = command_line_message("command-line-programs.write-raised-needs-staged"));
            *code = WRONG;
            return 1;
        }
        VerbaLinea err_msg = {scratch->err_buf, EMBED_SIZEOF(scratch->err_buf), 0ULL};
        *code = EMBED_CALL(cli_raised_from.copy_over, CliRaisedFromCfg, .from = args->words[1], .to = args->words[2],
                           .err_msg = &err_msg)
                    ? 0
                    : EMBED_CALL(programs_fail, CommandLineProgramsCtx, .err_msg = &err_msg, .code = 1);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->first, .other = "tessera-raised", .cap = POOL_BYTES}))
    {
        if (args->count < 4u)
        {
            EMBED_CALL(command_line_internal.err, CommandLineCommandLineCtx,
                       .text = command_line_message("command-line-programs.tessera-raised-needs-job"));
            *code = WRONG;
            return 1;
        }
        *code = tessera_service_program(args->words, args->count);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->first, .other = "deploy", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(programs_deploy, CommandLineProgramsCtx, .scratch = scratch, .named = args->named,
                           .words = args->words, .count = args->count);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->first, .other = "libraries", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(programs_libraries, CommandLineProgramsCtx, .scratch = scratch, .words = args->words,
                           .count = args->count);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->first, .other = "sea", .cap = POOL_BYTES}))
    {
        *code = EMBED_CALL(programs_sea, CommandLineProgramsCtx, .scratch = scratch, .words = args->words,
                           .count = args->count);
        return 1;
    }
    return 0;
}

int command_line_line_program(const CommandLineWordsCtx *args)
{
    CliProgramsScratch *const scratch =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*scratch), g_command_line_owner);
    // where the cells cannot meet the call, it ends the run as a step that could not start
    if (scratch == EMBED_NULL)
    {
        *args->code = NO_CODE;
        return 1;
    }
    // the cell starts zero, as the statics did
    memor.set(&(MemoriaCfg){.dst = scratch, .val = 0, .bytes = EMBED_SIZEOF(*scratch)});
    const int done = cli_line_program_with(args, scratch);
    g_platform_guard->buf_release(scratch, g_command_line_owner);
    return done;
}
