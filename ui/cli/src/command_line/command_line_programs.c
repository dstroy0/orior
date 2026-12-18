// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_programs.c: the command line's words that are programs of their own. The word `write-raised` copies a
// file that impero staged over the file that the reader gave the rights to write. The word `tessera-raised` runs a job
// of tessera's service with the rights that the reader gave (tessera_service.h). The word `deploy` previews, sends or
// rolls back a deployment that the tree names. The word `libraries` reports what a program loads and from where.
//
// The word `sea` builds a script into Node's single executable. The word `bake` writes the sheet of a skeleton of
// reddo2d, or of each skeleton that a game of reddo2d names
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/reddo/reddo2d/answer.h"
#include "../../../../includes/reddo/reddo2d/game.h"
#include "../../../../includes/reddo/reddo2d/sheet.h"
#include "../../../../includes/sea/sea.h"
#include "../../../../includes/tessera_service/tessera_service.h"
#include "../deploy/deploy.h"
#include "../machine/raised.h"
#include "../programs/binary.h"
#include "../../../../includes/executables/executables.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "catalog_internal.h"
#include "../../../../includes/command_line/command_line_internal.h"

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

// The file at `path` read once into a temporary cell at its size, into `text_out` with its bytes in `got_out`. The
// answer is REDDO2D_READ, REDDO2D_UNREAD for a file that does not read, REDDO2D_TOO_LARGE past 64 MiB, or
// REDDO2D_NO_CELL. The caller gives back the cell where it is not NULL
static unsigned int programs_file_read(const char *path, char **text_out, unsigned long long *got_out)
{
    unsigned long long size = 0ULL;
    unsigned int answer = !platform_file_size(path, &size) ? REDDO2D_UNREAD
                          : (size >= REDDO2D_FILE_BYTES)   ? REDDO2D_TOO_LARGE
                                                           : REDDO2D_READ;
    char *const text = (answer == REDDO2D_READ)
                           ? g_platform_guard->temporary_buf_alloc((size_t)size + 1u, g_cli_command_line_owner)
                           : NULL;
    answer = ((answer == REDDO2D_READ) && (text == NULL)) ? REDDO2D_NO_CELL : answer;
    answer = ((answer == REDDO2D_READ) && !platform_file_read(path, text, size, got_out)) ? REDDO2D_UNREAD : answer;
    *text_out = text;
    return answer;
}

// The sheet of the skeleton at `path` written into the folder `out`, made where it is not there. Each page is a PNG
// beside the atlas. A refusal goes to the errors as a compiler gives a fault: the path, the line and the reason. The
// answer is 0, or CLI_WRONG for a refusal
static int programs_skeleton_baked(const CommandLineProgramsCtx *args, const char *path, const char *out)
{
    // the sheet is too large for the stack, and a run of impero makes one sheet at a time
    static Reddo2dSheet s_sheet;
    char *text = NULL;
    unsigned long long got = 0ULL;
    unsigned int answer = programs_file_read(path, &text, &got);
    answer = ((answer == REDDO2D_READ) && !platform_folders_made(out, 0755u)) ? REDDO2D_UNWRITTEN : answer;
    char folder[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = path, .out = folder))
    {
        folder[0] = '.';
        folder[1] = '\0';
    }
    unsigned int line = 0u;
    unsigned int step = REDDO2D_SHEET_SKELETON;
    // the text is under 64 MiB, as checked, and fits an unsigned int
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_sheet.written, Reddo2dSheetCfg, .text = text, .length = (unsigned int)got,
                              .folder = folder, .page_side = REDDO2D_BAKE_SIDE, .sheet = &s_sheet,
                              .owner = g_cli_command_line_owner, .line_out = &line, .step_out = &step, .out = out)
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

// The refusal of the game at `path` to the errors. It gives the path, the line where it is not 0, and the reason of
// the answers table of game_format.md. The answer is CLI_WRONG
static int programs_game_refused(const CommandLineProgramsCtx *args, const char *path, unsigned int line,
                                 unsigned int answer)
{
    VerbaLinea refusal = {args->scratch->line, sizeof(args->scratch->line), 0ULL};
    mmgr_line_put(&refusal, path);
    if (line != 0u)
    {
        mmgr_line_ch(&refusal, ':');
        mmgr_line_decimal(&refusal, line, 1u);
    }
    mmgr_line_put(&refusal, ": ");
    mmgr_line_put(&refusal, EMBED_CALL(reddo2d_answer.reason, Reddo2dAnswerCfg, .answer = answer, .game = 1u));
    EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = args->scratch->line,
               .size = mmgr_line_ok(&refusal) ? refusal.at : 0ULL);
    return CLI_WRONG;
}

// Each skeleton that an atlas of the game at `path` names, baked into the folder `out`. The game reads whole into a
// temporary cell, which the call gives back. An atlas that names a `.atlas` file is a sheet already, and the call
// passes it. Each skeleton bakes, though one before it refuses. The answer is 0, or CLI_WRONG where one refuses
static int programs_game_baked(const CommandLineProgramsCtx *args, const char *path, const char *out)
{
    char *text = NULL;
    unsigned long long got = 0ULL;
    unsigned int answer = programs_file_read(path, &text, &got);
    Reddo2dGameCounts counts;
    // the text is under REDDO2D_FILE_BYTES, as the read checked, and fits an unsigned int
    const unsigned int length = (unsigned int)got;
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_game.counted, Reddo2dGameCfg, .text = text, .length = length,
                                                   .counts_out = &counts)
                                      : answer;
    const unsigned long long bytes =
        (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_game.bytes, Reddo2dGameCfg, .counts = &counts) : 0ULL;
    // the bytes of the tables are under the bound of the game, which a size_t holds
    void *const cell = (answer == REDDO2D_READ)
                           ? g_platform_guard->temporary_buf_alloc((size_t)bytes, g_cli_command_line_owner)
                           : NULL;
    answer = ((answer == REDDO2D_READ) && (cell == NULL)) ? REDDO2D_NO_CELL : answer;
    Reddo2dGame game;
    unsigned int line = 0u;
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_game.laid, Reddo2dGameCfg, .counts = &counts, .cell = cell, .game = &game);
        answer = EMBED_CALL(reddo2d_game.read, Reddo2dGameCfg, .text = text, .length = length, .game = &game,
                            .owner = g_cli_command_line_owner, .line_out = &line);
    }
    if (text != NULL)
    {
        g_platform_guard->buf_release(text, g_cli_command_line_owner);
    }
    if (answer != REDDO2D_READ)
    {
        if (cell != NULL)
        {
            g_platform_guard->buf_release(cell, g_cli_command_line_owner);
        }
        return programs_game_refused(args, path, line, answer);
    }
    char folder[CLI_PATH_MAX_LEN];
    const int parent =
        EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = path, .out = folder);
    int code = 0;
    for (unsigned int at = 0u; at < game.count.atlases; at += 1u)
    {
        const Reddo2dGameFile *const named = &game.atlases[at];
        char skeleton[CLI_PATH_MAX_LEN];
        VerbaLinea joined = mmgr_line_over(skeleton, CLI_PATH_MAX_LEN);
        mmgr_line_put(&joined, parent ? folder : ".");
        mmgr_line_ch(&joined, '/');
        mmgr_line_put(&joined, named->path);
        const int whole = mmgr_line_finish(&joined) != 0ULL;
        if (!whole)
        {
            code |= programs_game_refused(args, path, named->line, REDDO2D_TEXT_LONG);
        }
        else if (cli_catalog_is_skeleton(&(CliNameCfg){.name = skeleton}))
        {
            code |= programs_skeleton_baked(args, skeleton, out);
        }
    }
    g_platform_guard->buf_release(cell, g_cli_command_line_owner);
    return code;
}

// `imp bake <skeleton|game> <folder>`: the sheet of the skeleton written into the folder, made where it is not there.
// For a game, each skeleton that its atlases name bakes into the folder
EMBED_INLINE int programs_bake(const CommandLineProgramsCtx *args)
{
    if (args->count < 3u)
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-programs.bake-usage"));
        return CLI_WRONG;
    }
    return cli_catalog_is_game(&(CliNameCfg){.name = args->words[1]})
               ? programs_game_baked(args, args->words[1], args->words[2])
               : programs_skeleton_baked(args, args->words[1], args->words[2]);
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
