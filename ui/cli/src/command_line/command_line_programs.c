// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_programs.c: the command line's words that are programs of their own. The word `write-raised` copies a
// file that impero staged over the file that the reader gave the rights to write. The word `tessera-raised` runs a job
// of tessera's service with the rights that the reader gave (tessera_service.h). The word `deploy` previews, sends or
// rolls back a deployment that the tree names. The word `libraries` reports what a program loads and from where. The
// word `sea` builds a script into Node's single executable
#include "../../../../includes/reddo2d/sheet.h"
#include "../deploy/deploy.h"
#include "../machine/raised.h"
#include "../machine/tessera_service.h"
#include "../messages/messages.h"
#include "../programs/binary.h"
#include "../programs/executables.h"
#include "../programs/sea.h"
#include "../toolchains/toolchains.h"
#include "callback_cfg.h"
#include "command_line_internal.h"

// What the call reads a program's libraries with, a cell taken as it reads them. That is the report of what it loads,
// and the PATH of orior's jobs, whose folders the call looks in
typedef struct
{
    CliBinaryReport report;
    char path[CLI_PATH_TEXT];
} CliProgramsReadState;

// What one call works in: its scratch texts, a cell of the temporary tier that each entry takes and gives back
typedef struct
{
    char err_buf[1u << 14u];
    char line[1u << 16u];
} CliProgramsScratch;

// a line printed written to the output
static void programs_out(const CliEachLineSizeCfg *args)
{
    unsigned long long size = args->size;
    EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = args->line,
               .size = size);
}

// a line printed written to the errors
static void programs_err(const CliEachLineSizeCfg *args)
{
    unsigned long long size = args->size;
    EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = args->line,
               .size = size);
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
    EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = args->err_msg->out,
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
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-programs.deploy-usage"));
        return CLI_WRONG;
    }
    char root_text[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
    if ((named != NULL) ? !EMBED_CALL(cli_command_line_named.tree, CliCommandLineNamedCfg, .named = named,
                                      .root = root_text, .err_msg = &err_msg)
                        : !EMBED_CALL(cli_path_capacity_internal.folder_current, CliPathCapacityCtx,
                                      .path_out = root_text, .capacity_bytes = sizeof(root_text)))
    {
        if (named == NULL)
        {
            mmgr_line_put(&err_msg, cli_message("command-line-programs.impero-finds-no-folder"));
        }
        return EMBED_CALL(programs_fail, CommandLineProgramsCtx, .err_msg = &err_msg, .code = CLI_NO_CODE);
    }
    const int replace =
        (args->count > 3u) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->words[3], .other = "replace them", .cap = CLI_POOL_BYTES}));
    const int remove =
        (args->count > 4u) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->words[4], .other = "delete them", .cap = CLI_POOL_BYTES}));
    if (!EMBED_CALL(cli_deploy_root.run, CliDeployRootCfg, .root = root_text, .name = args->words[1], .act = act,
                    .replace = replace, .remove = remove, .print = programs_out, .context = NULL, .err_msg = &err_msg))
    {
        return EMBED_CALL(programs_fail, CommandLineProgramsCtx, .err_msg = &err_msg, .code = CLI_WRONG);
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
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-programs.libraries-needs-program-read"));
        return CLI_WRONG;
    }
    CliProgramsReadState *const read_state =
        g_platform_guard->temporary_buf_alloc(sizeof(*read_state), g_cli_command_line_owner);
    if (read_state == NULL)
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("binary-elf.not-enough-memory-read"));
        return CLI_WRONG;
    }
    EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = read_state->path,
               .size = sizeof(read_state->path));
    // the PATH's folders in the cell the process holds them in
    const CliToolchainsFolders folders = cli_toolchains_run_folders();
    VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
    const int read = EMBED_CALL(cli_binary_path_orior_path.read, CliBinaryPathOriorPathCfg, .path = args->words[1],
                                .orior_path = folders.cell, .count = folders.count, .report = &read_state->report,
                                .err_msg = &err_msg);
    if (!read)
    {
        g_platform_guard->buf_release(read_state, g_cli_command_line_owner);
        return EMBED_CALL(programs_fail, CommandLineProgramsCtx, .err_msg = &err_msg, .code = CLI_WRONG);
    }
    const CliBinaryReport *const report = &read_state->report;
    for (unsigned int at = 0u; at < report->libraries; at += 1u)
    {
        const CliLibrary *const one = &report->library[at];
        VerbaLinea line = {args->scratch->line, sizeof(args->scratch->line), 0ULL};
        mmgr_line_put(&line, one->name);
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, (one->found < (sizeof(s_found) / sizeof(s_found[0]))) ? s_found[one->found] : "");
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, one->has_at ? one->at : "");
        EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = args->scratch->line,
                   .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    }
    const QuerySink sink = {programs_err, NULL};
    EMBED_CALL(cli_binary_report.report_print, CliBinaryReportCfg, .report_read = report, .sink = sink);
    g_platform_guard->buf_release(read_state, g_cli_command_line_owner);
    return 0;
}

// `imp sea <script> <program> [module]`: the script built into Node's single executable
EMBED_INLINE int programs_sea(const CommandLineProgramsCtx *args)
{
    if (args->count < 3u)
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-programs.sea-usage"));
        return CLI_WRONG;
    }
    const int module = (args->count > 3u) &&
                       (cellul.eq(&(CatenaFinitaCfg){.src = args->words[3], .other = "module", .cap = CLI_POOL_BYTES}));
    char node[CLI_PATH_MAX_LEN];
    char made[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {args->scratch->err_buf, sizeof(args->scratch->err_buf), 0ULL};
    const QuerySink sink = {programs_out, NULL};
    if (!EMBED_CALL(cli_executables_tool.program, CliExecutablesToolCfg, .tool = "node", .name = "node", .path = node,
                    .err_msg = &err_msg) ||
        !EMBED_CALL(cli_sea_node.build, CliSeaNodeCfg, .node = node, .main = args->words[1], .output = args->words[2],
                    .module = module, .sink = sink, .made = made, .err_msg = &err_msg))
    {
        return EMBED_CALL(programs_fail, CommandLineProgramsCtx, .err_msg = &err_msg, .code = CLI_WRONG);
    }
    VerbaLinea line = {args->scratch->line, sizeof(args->scratch->line), 0ULL};
    mmgr_line_put(&line, "made ");
    mmgr_line_put(&line, made);
    EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = args->scratch->line,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    return 0;
}

// `imp bake <skeleton> <folder>`: the sheet of the skeleton written into the folder, made where it is not there. Each
// page is a PNG beside the atlas. The text reads once into a cell at its size. A refusal goes to the errors as a
// compiler gives a fault: the path, the line and the reason
EMBED_INLINE int programs_bake(const CommandLineProgramsCtx *args)
{
    // the sheet is too large for the stack, and a run of impero makes one sheet at a time
    static Reddo2dSheet s_sheet;
    if (args->count < 3u)
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-programs.bake-usage"));
        return CLI_WRONG;
    }
    const char *const path = args->words[1];
    unsigned long long size = 0ULL;
    // a skeleton past 64 MiB is past its bound, and the read refuses it as it reads the size
    unsigned int answer = !platform_file_size(path, &size) ? REDDO2D_NAME_UNKNOWN
                          : (size >= (1ULL << 26u))        ? REDDO2D_TOO_LARGE
                                                           : REDDO2D_READ;
    char *const text = (answer == REDDO2D_READ)
                           ? g_platform_guard->temporary_buf_alloc((size_t)size + 1u, g_cli_command_line_owner)
                           : NULL;
    unsigned long long got = 0ULL;
    answer = ((answer == REDDO2D_READ) && (text == NULL)) ? REDDO2D_NO_CELL : answer;
    answer = ((answer == REDDO2D_READ) && !platform_file_read(path, text, size, &got)) ? REDDO2D_NAME_UNKNOWN : answer;
    answer = ((answer == REDDO2D_READ) && !platform_folders_made(args->words[2], 0755u)) ? REDDO2D_UNWRITTEN : answer;
    char folder[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = path, .out = folder))
    {
        folder[0] = '.';
        folder[1] = '\0';
    }
    unsigned int line = 0u;
    unsigned int step = REDDO2D_SHEET_SKELETON;
    // the text is under 64 MiB, as checked, and fits an unsigned int
    answer =
        (answer == REDDO2D_READ)
            ? EMBED_CALL(reddo2d_sheet.written, Reddo2dSheetCfg, .text = text, .length = (unsigned int)got,
                         .folder = folder, .page_side = REDDO2D_BAKE_SIDE, .sheet = &s_sheet,
                         .owner = g_cli_command_line_owner, .line_out = &line, .step_out = &step, .out = args->words[2])
            : answer;
    if (text != NULL)
    {
        g_platform_guard->buf_release(text, g_cli_command_line_owner);
    }
    if (answer == REDDO2D_READ)
    {
        return 0;
    }
    VerbaLinea refusal = {args->scratch->line, sizeof(args->scratch->line), 0ULL};
    EMBED_CALL(reddo2d_sheet.refusal_put, Reddo2dSheetCfg, .sheet = &s_sheet, .path = path, .answer = answer,
               .line = line, .step = step, .text_out = &refusal);
    EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = args->scratch->line,
               .size = mmgr_line_ok(&refusal) ? refusal.at : 0ULL);
    return CLI_WRONG;
}

// cli_line_program, with its scratch texts in the cell `scratch`
static int cli_line_program_with(const CliCommandLineWordsCtx *args, CliProgramsScratch *scratch)
{
    int *code = args->code;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->first, .other = "write-raised", .cap = CLI_POOL_BYTES}))
    {
        if (args->count < 3u)
        {
            EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                       .text = cli_message("command-line-programs.write-raised-needs-staged"));
            *code = CLI_WRONG;
            return 1;
        }
        VerbaLinea err_msg = {scratch->err_buf, sizeof(scratch->err_buf), 0ULL};
        *code = EMBED_CALL(cli_raised_from.copy_over, CliRaisedFromCfg, .from = args->words[1], .to = args->words[2],
                           .err_msg = &err_msg)
                    ? 0
                    : EMBED_CALL(programs_fail, CommandLineProgramsCtx, .err_msg = &err_msg, .code = 1);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->first, .other = "tessera-raised", .cap = CLI_POOL_BYTES}))
    {
        if (args->count < 4u)
        {
            EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                       .text = cli_message("command-line-programs.tessera-raised-needs-job"));
            *code = CLI_WRONG;
            return 1;
        }
        *code = cli_tessera_service_program(args->words, args->count);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->first, .other = "deploy", .cap = CLI_POOL_BYTES}))
    {
        *code = EMBED_CALL(programs_deploy, CommandLineProgramsCtx, .scratch = scratch, .named = args->named,
                           .words = args->words, .count = args->count);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->first, .other = "libraries", .cap = CLI_POOL_BYTES}))
    {
        *code = EMBED_CALL(programs_libraries, CommandLineProgramsCtx, .scratch = scratch, .words = args->words,
                           .count = args->count);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->first, .other = "sea", .cap = CLI_POOL_BYTES}))
    {
        *code = EMBED_CALL(programs_sea, CommandLineProgramsCtx, .scratch = scratch, .words = args->words,
                           .count = args->count);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->first, .other = "bake", .cap = CLI_POOL_BYTES}))
    {
        *code = EMBED_CALL(programs_bake, CommandLineProgramsCtx, .scratch = scratch, .words = args->words,
                           .count = args->count);
        return 1;
    }
    return 0;
}

int cli_line_program(const CliCommandLineWordsCtx *args)
{
    CliProgramsScratch *const scratch =
        g_platform_guard->temporary_buf_alloc(sizeof(*scratch), g_cli_command_line_owner);
    // where the cells cannot meet the call, it ends the run as a step that could not start
    if (scratch == NULL)
    {
        *args->code = CLI_NO_CODE;
        return 1;
    }
    // the cell starts zero, as the statics did
    memor.set(&(MemoriaCfg){.dst = scratch, .val = 0, .bytes = sizeof(*scratch)});
    const int done = cli_line_program_with(args, scratch);
    g_platform_guard->buf_release(scratch, g_cli_command_line_owner);
    return done;
}
